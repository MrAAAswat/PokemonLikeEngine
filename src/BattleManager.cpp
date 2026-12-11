#include "BattleManager.hpp"
#include "MoveDatabase.hpp"
#include "TypeChart.hpp"
#include "ItemHelper.hpp"
#include "ItemDatabase.hpp"
#include "PokemonDatabase.hpp"
#include "Util/Logger.hpp"
#include <cstdlib>
#include <cmath>
#include <algorithm>

BattleManager::BattleManager(std::shared_ptr<Pokemon> playerPokemon,
                             std::shared_ptr<Pokemon> enemyPokemon,
                             bool isWild)
    : m_IsWildBattle(isWild),
      m_LastEnemyMove(""),
      m_PlayerPokemon(playerPokemon),
      m_EnemyPokemon(enemyPokemon),
      m_State(BattleState::SELECTING_ACTION) {
    if (m_PlayerPokemon) m_PlayerPokemon->ResetStatStages();
    if (m_EnemyPokemon) m_EnemyPokemon->ResetStatStages();
}

float BattleManager::StatStageMultiplier(int stage) {
    return stage >= 0 ? (2.0f + stage) / 2.0f : 2.0f / (2.0f - stage);
}

float BattleManager::AccuracyStageMultiplier(int stage) {
    return stage >= 0 ? (3.0f + stage) / 3.0f : 3.0f / (3.0f - stage);
}

// A battle stat after its stage: Attack, Defense, Sp. Atk, Sp. Def or Speed.
static float StagedStat(const Pokemon& p, BattleStat stat, int value) {
    return value * BattleManager::StatStageMultiplier(p.GetStatStage(stat));
}

// ==========================================
// HELPERS
// ==========================================
static float TotalEffectiveness(PokemonType moveType, const Pokemon& defender) {
    return TypeChart::GetEffectiveness(moveType, defender);
}

static bool HasType(const Pokemon& p, PokemonType t) {
    return p.GetType1() == t || p.GetType2() == t;
}

static bool Chance(int percent) {
    return (rand() % 100) < percent;
}

// ==========================================
// DAMAGE CALCULATION
// ==========================================
int BattleManager::CalculateDamage(Pokemon* attacker, Pokemon* defender,
                                    const std::string& moveName) {
    if (!MoveDatabase::HasMove(moveName)) {
        LOG_ERROR("Move '{}' not found in MoveDatabase!", moveName);
        return 0;
    }

    const MoveData& move = MoveDatabase::GetMove(moveName);
    if (move.category == MoveCategory::STATUS) return 0;
    if (move.power <= 0) return 0;

    // 1. Pick correct attack/defense stats based on move category, with stat stages
    const bool physical = move.category == MoveCategory::PHYSICAL;
    const float atk = physical
        ? StagedStat(*attacker, BattleStat::ATTACK, attacker->GetAttack())
        : StagedStat(*attacker, BattleStat::SP_ATTACK, attacker->GetSpecialAttack());
    const float def = std::max(1.0f, physical
        ? StagedStat(*defender, BattleStat::DEFENSE, defender->GetDefense())
        : StagedStat(*defender, BattleStat::SP_DEFENSE, defender->GetSpecialDefense()));

    // 2. Gen 1 damage formula
    float base = ((2.0f * attacker->GetLevel() / 5.0f) + 2.0f)
                 * move.power * (atk / def)
                 / 50.0f + 2.0f;

    // 3. STAB (Same Type Attack Bonus) — 1.5x if move type matches attacker type.
    //    Struggle never gets STAB.
    float stab = 1.0f;
    if (moveName != STRUGGLE_MOVE && HasType(*attacker, move.type)) {
        stab = 1.5f;
    }

    // 4. Type effectiveness against defender (handles dual types)
    float effectiveness = TotalEffectiveness(move.type, *defender);

    // 5. A burned Pokemon's physical moves do half damage
    float burn = (attacker->GetStatus() == StatusCondition::BURN &&
                  move.category == MoveCategory::PHYSICAL) ? 0.5f : 1.0f;

    // 6. Random factor (217-255 / 255, same as Gen 1)
    float randomFactor = (float)(rand() % 39 + 217) / 255.0f;

    int damage = static_cast<int>(base * stab * effectiveness * burn * randomFactor);

    // Always deal at least 1 damage if the move isn't immune
    if (effectiveness > 0.0f && damage < 1) damage = 1;

    return damage;
}

// ==========================================
// ACCURACY CHECK
// ==========================================
static bool AccuracyCheck(int moveAccuracy, const Pokemon& attacker, const Pokemon& defender) {
    if (moveAccuracy <= 0) return true;   // 0 = never misses (Swift, self-targeting moves)
    const int stage = std::clamp(attacker.GetStatStage(BattleStat::ACCURACY) -
                                     defender.GetStatStage(BattleStat::EVASION),
                                 -Pokemon::MAX_STAT_STAGE, Pokemon::MAX_STAT_STAGE);
    const float chance = moveAccuracy * BattleManager::AccuracyStageMultiplier(stage);
    return (rand() % 100) < chance;
}

// ==========================================
// EFFECTIVENESS MESSAGE
// ==========================================
static std::string EffectivenessMessage(PokemonType moveType,
                                         Pokemon* defender) {
    float e = TotalEffectiveness(moveType, *defender);

    if (e == 0.0f)  return "It doesn't affect " + defender->GetName() + "!";
    if (e < 1.0f)   return "It's not very effective...";
    if (e > 1.0f)   return "It's super effective!";
    return "";
}

// ==========================================
// SELECT ACTION (called by BattleUI)
// ==========================================
BattleManager::TurnResult BattleManager::SelectAction(Action action) {
    TurnResult result;

    switch (action) {
        case Action::FIGHT:
            m_State = BattleState::SELECTING_MOVE;
            result.Say("Choose a move!");
            break;

        case Action::RUN:
            result = TryEscape();
            break;

        case Action::BAG:
            result.Say("Choose an item!");
            // BattleUI handles switching to bag screen
            break;

        case Action::POKEMON:
            result.Say("Choose a Pokemon!");
            // BattleUI handles switching to party screen
            break;
    }

    return result;
}

// ==========================================
// SPEED & STATE
// ==========================================
int BattleManager::EffectiveSpeed(const Pokemon& pokemon) const {
    int speed = static_cast<int>(StagedStat(pokemon, BattleStat::SPEED, pokemon.GetSpeed()));
    if (pokemon.GetStatus() == StatusCondition::PARALYSIS) speed /= 2;
    return speed;
}

void BattleManager::UpdateStateFromResult(const TurnResult& result) {
    if (result.playerFainted || m_PlayerPokemon->IsFainted()) {
        m_State = BattleState::BATTLE_LOST;
    } else if (result.enemyFainted || m_EnemyPokemon->IsFainted()) {
        m_State = BattleState::BATTLE_WON;
    } else {
        m_State = BattleState::SELECTING_ACTION;
    }
}

static void Append(BattleManager::TurnResult& into, const BattleManager::TurnResult& from) {
    into.events.insert(into.events.end(), from.events.begin(), from.events.end());
    into.playerFainted = into.playerFainted || from.playerFainted;
    into.enemyFainted  = into.enemyFainted  || from.enemyFainted;
    into.expGained    += from.expGained;
}

// ==========================================
// SELECT MOVE (called by BattleUI after player picks)
// ==========================================
BattleManager::TurnResult BattleManager::SelectMove(int moveIndex) {
    TurnResult result;

    auto moves = m_PlayerPokemon->GetMoves();
    bool struggle = !m_PlayerPokemon->HasUsableMove();

    if (struggle) {
        moveIndex = -1;
        result.Say(m_PlayerPokemon->GetName() + " has no moves left!");
    } else if (moveIndex < 0 || moveIndex >= (int)moves.size()) {
        result.Say("No move in that slot!");
        return result;
    } else if (m_PlayerPokemon->GetMovePP(moveIndex) <= 0) {
        result.Say("There's no PP left for this move!");
        return result;
    }

    // --- SPEED CHECK: faster Pokemon attacks first ---
    // Speed ties are a coin flip.
    const int playerSpeed = EffectiveSpeed(*m_PlayerPokemon);
    const int enemySpeed  = EffectiveSpeed(*m_EnemyPokemon);
    bool playerGoesFirst = playerSpeed > enemySpeed ||
                           (playerSpeed == enemySpeed && Chance(50));

    if (playerGoesFirst) {
        Append(result, ExecuteMove(true, moveIndex));
        if (!m_EnemyPokemon->IsFainted() && !m_PlayerPokemon->IsFainted()) {
            Append(result, ExecuteMove(false, ChooseEnemyMove()));
        }
    } else {
        Append(result, ExecuteMove(false, ChooseEnemyMove()));
        if (!m_PlayerPokemon->IsFainted() && !m_EnemyPokemon->IsFainted()) {
            Append(result, ExecuteMove(true, moveIndex));
        }
    }

    ApplyEndOfTurn(result);
    UpdateStateFromResult(result);
    return result;
}

// ==========================================
// STATUS CONDITIONS
// ==========================================
bool BattleManager::CanAct(Pokemon& pokemon, TurnResult& result) {
    const std::string name = pokemon.GetName();

    switch (pokemon.GetStatus()) {
        case StatusCondition::SLEEP:
            if (pokemon.GetSleepTurns() > 0) {
                pokemon.SetSleepTurns(pokemon.GetSleepTurns() - 1);
                result.Say(name + " is fast asleep.");
                return false;
            }
            pokemon.CureStatus();
            result.Say(name + " woke up!");
            return true;

        case StatusCondition::FREEZE:
            if (Chance(20)) {
                pokemon.CureStatus();
                result.Say(name + " thawed out!");
                return true;
            }
            result.Say(name + " is frozen solid!");
            return false;

        case StatusCondition::PARALYSIS:
            if (Chance(25)) {
                result.Say(name + " is paralyzed! It can't move!");
                return false;
            }
            return true;

        default:
            return true;
    }
}

bool BattleManager::ApplyStatChanges(Pokemon& target, const MoveData& move, bool isStatusMove,
                                     TurnResult& result) {
    bool changed = false;
    for (const auto& [stat, delta] : move.statChanges) {
        const int applied = target.ChangeStatStage(stat, delta);
        const std::string who = target.GetName() + "'s " + BattleStatName(stat);
        if (applied > 0) {
            result.Say(who + (applied >= 3 ? " rose drastically!" : applied == 2 ? " rose sharply!" : " rose!"));
        } else if (applied < 0) {
            result.Say(who + (applied <= -3 ? " severely fell!" : applied == -2 ? " harshly fell!" : " fell!"));
        } else if (isStatusMove) {
            // Only a move used for its stat change says it can't go further.
            result.Say(who + (delta > 0 ? " won't go any higher!" : " won't go any lower!"));
        }
        changed = changed || applied != 0;
    }
    return changed;
}

std::string BattleManager::TryInflictStatus(Pokemon& target, const MoveData& move, bool isStatusMove) {
    const StatusCondition status = move.effect;
    const std::string name = target.GetName();
    const std::string failed = isStatusMove ? "But it failed!" : "";

    if (status == StatusCondition::NONE || target.IsFainted()) return failed;

    if (target.GetStatus() != StatusCondition::NONE) return failed;

    // Status moves follow type immunities (Thunder Wave can't hit Ground types).
    if (isStatusMove && TotalEffectiveness(move.type, target) == 0.0f) {
        return "It doesn't affect " + name + "...";
    }

    // Types that can't get a status.
    bool immune =
        (status == StatusCondition::POISON    && (HasType(target, PokemonType::POISON) ||
                                                  HasType(target, PokemonType::STEEL))) ||
        (status == StatusCondition::BURN      && HasType(target, PokemonType::FIRE)) ||
        (status == StatusCondition::PARALYSIS && HasType(target, PokemonType::ELECTRIC)) ||
        (status == StatusCondition::FREEZE    && HasType(target, PokemonType::ICE));
    if (immune) {
        return isStatusMove ? "It doesn't affect " + name + "..." : "";
    }

    target.SetStatus(status);
    switch (status) {
        case StatusCondition::POISON:    return name + " was poisoned!";
        case StatusCondition::BURN:      return name + " was burned!";
        case StatusCondition::PARALYSIS: return name + " is paralyzed! It may be unable to move!";
        case StatusCondition::SLEEP:
            target.SetSleepTurns(1 + rand() % 3);   // can't move for 1-3 turns
            return name + " fell asleep!";
        case StatusCondition::FREEZE:    return name + " was frozen solid!";
        default:                         return "";
    }
}

void BattleManager::ApplyEndOfTurn(TurnResult& result) {
    for (bool playerSide : {true, false}) {
        Pokemon& p = playerSide ? *m_PlayerPokemon : *m_EnemyPokemon;
        if (p.IsFainted()) continue;

        std::string text;
        int damage = 0;
        if (p.GetStatus() == StatusCondition::POISON) {
            damage = std::max(1, p.GetMaxHP() / 8);
            text = p.GetName() + " is hurt by poison!";
        } else if (p.GetStatus() == StatusCondition::BURN) {
            damage = std::max(1, p.GetMaxHP() / 16);
            text = p.GetName() + " is hurt by its burn!";
        } else {
            continue;
        }

        p.TakeDamage(damage);
        result.Say(text);
        result.Add(BattleEvent::Hp(playerSide, p.GetCurrentHP()));
        if (p.IsFainted()) HandleFaint(playerSide, result);
    }
}

// ==========================================
// FAINTING & EXPERIENCE
// ==========================================
void BattleManager::HandleFaint(bool playerSide, TurnResult& result) {
    Pokemon& p = playerSide ? *m_PlayerPokemon : *m_EnemyPokemon;
    result.Say(p.GetName() + " fainted!");
    if (playerSide) {
        result.playerFainted = true;
    } else {
        result.enemyFainted = true;
        AwardExp(result);
    }
}

void BattleManager::AwardExp(TurnResult& result) {
    if (m_ExpAwarded || m_PlayerPokemon->IsFainted()) return;
    m_ExpAwarded = true;

    Pokemon& player = *m_PlayerPokemon;
    int exp = PokemonDatabase::ExpYield(*m_EnemyPokemon, !m_IsWildBattle);
    result.expGained += exp;
    result.Say(player.GetName() + " gained " + std::to_string(exp) + " EXP!");
    for (auto& e : LevelUpEvents(player, player.GainExp(exp))) result.Add(std::move(e));
}

BattleEvents BattleManager::LevelUpEvents(Pokemon& pokemon, const std::vector<int>& levels, int partyIndex) {
    BattleEvents events;
    for (int level : levels) {
        events.push_back(BattleEvent::LevelUp());
        events.push_back(BattleEvent::Message(pokemon.GetName() + " grew to Lv. " + std::to_string(level) + "!"));

        for (const std::string& move : PokemonDatabase::GetMovesLearnedAt(pokemon.GetName(), level)) {
            if (pokemon.KnowsMove(move)) continue;
            if (pokemon.LearnMove(move)) {
                events.push_back(BattleEvent::Message(pokemon.GetName() + " learned " + move + "!"));
            } else {
                // Four moves already: the UI asks which one to forget.
                events.push_back(BattleEvent::LearnMove(move, partyIndex));
            }
        }
    }
    return events;
}

// ==========================================
// EXECUTE ONE MOVE (shared by player and enemy)
// ==========================================
BattleManager::TurnResult BattleManager::ExecuteMove(bool attackerIsPlayer, int moveIndex) {
    TurnResult result;
    Pokemon& attacker = attackerIsPlayer ? *m_PlayerPokemon : *m_EnemyPokemon;
    Pokemon& defender = attackerIsPlayer ? *m_EnemyPokemon  : *m_PlayerPokemon;

    // 1. Sleep / freeze / paralysis may stop the move
    if (!CanAct(attacker, result)) return result;

    const bool struggle = moveIndex < 0;
    const std::string moveName = struggle ? STRUGGLE_MOVE : attacker.GetMoves()[moveIndex];
    const MoveData& move = MoveDatabase::GetMove(moveName);
    if (!struggle) attacker.UseMovePP(moveIndex);
    if (!attackerIsPlayer) m_LastEnemyMove = moveName;

    // 2. "used" text comes first
    result.Say(attacker.GetName() + " used " + moveName + "!");

    // 3. Accuracy Check
    if (!AccuracyCheck(move.accuracy, attacker, defender)) {
        result.Say(attacker.GetName() + "'s attack missed!");
        return result;
    }

    // 4. Animation (after the "used" text, before damage)
    result.Add(BattleEvent::Animation(move.animation_key, /*targetIsPlayer=*/!attackerIsPlayer));

    // 5. Status moves: apply their effect and stop
    if (move.category == MoveCategory::STATUS) {
        bool hasEffect = false;
        if (move.effect != StatusCondition::NONE) {
            hasEffect = true;
            std::string statusMsg = TryInflictStatus(defender, move, true);
            if (!statusMsg.empty()) result.Say(statusMsg);
        }
        if (!move.statChanges.empty()) {
            hasEffect = true;
            ApplyStatChanges(move.statsSelf ? attacker : defender, move, true, result);
        }
        // Moves whose mechanic isn't implemented yet (see their "note" in moves.json)
        if (!hasEffect) result.Say("But nothing happened!");
        return result;
    }

    // 6. Damage Calculation & Application
    int damage = CalculateDamage(&attacker, &defender, moveName);
    defender.TakeDamage(damage);
    result.Add(BattleEvent::Hp(!attackerIsPlayer, defender.GetCurrentHP()));

    // 7. Effectiveness
    std::string effMsg = EffectivenessMessage(move.type, &defender);
    if (!effMsg.empty()) result.Say(effMsg);

    // 8. Secondary effects
    if (damage > 0 && !defender.IsFainted()) {
        if (defender.GetStatus() == StatusCondition::FREEZE && move.type == PokemonType::FIRE) {
            defender.CureStatus();
            result.Say(defender.GetName() + " thawed out!");
        } else if (move.effect != StatusCondition::NONE && Chance(move.effectChance)) {
            std::string statusMsg = TryInflictStatus(defender, move, false);
            if (!statusMsg.empty()) result.Say(statusMsg);
        }
    }

    // 9. Stat changes from a damaging move (Psychic, Bubble, Close Combat, ...)
    if (!move.statChanges.empty() && damage > 0 && Chance(move.statChance)) {
        Pokemon& target = move.statsSelf ? attacker : defender;
        if (!target.IsFainted()) ApplyStatChanges(target, move, false, result);
    }

    // 10. Struggle recoil: a quarter of the user's max HP
    if (struggle && damage > 0) {
        attacker.TakeDamage(std::max(1, attacker.GetMaxHP() / 4));
        result.Say(attacker.GetName() + " is damaged by recoil!");
        result.Add(BattleEvent::Hp(attackerIsPlayer, attacker.GetCurrentHP()));
    }

    // 11. Faint Check
    if (defender.IsFainted()) HandleFaint(!attackerIsPlayer, result);
    if (attacker.IsFainted()) HandleFaint(attackerIsPlayer, result);

    return result;
}

// ==========================================
// ENEMY TURN
// ==========================================
float BattleManager::ExpectedDamageScore(const Pokemon& attacker, const Pokemon& defender,
                                         const std::string& moveName) {
    if (!MoveDatabase::HasMove(moveName)) return 0.0f;
    const MoveData& move = MoveDatabase::GetMove(moveName);
    if (move.category == MoveCategory::STATUS || move.power <= 0) return 0.0f;

    const bool physical = move.category == MoveCategory::PHYSICAL;
    const float atk = physical
        ? StagedStat(attacker, BattleStat::ATTACK, attacker.GetAttack())
        : StagedStat(attacker, BattleStat::SP_ATTACK, attacker.GetSpecialAttack());
    const float def = std::max(1.0f, physical
        ? StagedStat(defender, BattleStat::DEFENSE, defender.GetDefense())
        : StagedStat(defender, BattleStat::SP_DEFENSE, defender.GetSpecialDefense()));
    const float stab = HasType(attacker, move.type) ? 1.5f : 1.0f;
    const float accuracy = move.accuracy <= 0 ? 1.0f : move.accuracy / 100.0f;

    return move.power * stab * TotalEffectiveness(move.type, defender) * accuracy * (atk / def);
}

int BattleManager::ChooseEnemyMove() const {
    // Moves with PP left; Struggle (-1) if there are none.
    const auto moves = m_EnemyPokemon->GetMoves();
    std::vector<int> usable;
    for (int i = 0; i < (int)moves.size(); ++i) {
        if (m_EnemyPokemon->GetMovePP(i) > 0) usable.push_back(i);
    }
    if (usable.empty()) return -1;

    // Wild Pokemon pick at random.
    if (m_IsWildBattle) return usable[rand() % usable.size()];

    // Trainers pick the move with the highest expected damage, breaking ties
    // at random. If nothing does damage (only status moves, or every move is
    // resisted to 0x), fall back to a random usable move.
    float bestScore = 0.0f;
    std::vector<int> best;
    for (int i : usable) {
        float score = ExpectedDamageScore(*m_EnemyPokemon, *m_PlayerPokemon, moves[i]);
        if (score > bestScore) {
            bestScore = score;
            best = {i};
        } else if (score > 0.0f && score == bestScore) {
            best.push_back(i);
        }
    }
    if (best.empty()) return usable[rand() % usable.size()];
    return best[rand() % best.size()];
}

// ==========================================
// RUNNING AWAY
// ==========================================
BattleManager::TurnResult BattleManager::TryEscape() {
    TurnResult result;
    if (!m_IsWildBattle) {
        result.Say("You can't run from a trainer battle!");
        return result;
    }

    // Main-series formula (Gen III+): always escape if at least as fast,
    // otherwise odds = playerSpeed * 128 / enemySpeed + 30 * attempts, out of 256.
    ++m_EscapeAttempts;
    const int playerSpeed = EffectiveSpeed(*m_PlayerPokemon);
    const int enemySpeed  = std::max(1, EffectiveSpeed(*m_EnemyPokemon));
    const int odds = playerSpeed * 128 / enemySpeed + 30 * m_EscapeAttempts;

    if (playerSpeed >= enemySpeed || odds > 255 || rand() % 256 < odds) {
        m_State = BattleState::BATTLE_ESCAPED;
        result.Say("Got away safely!");
        return result;
    }

    // A failed escape uses up the turn: the enemy attacks.
    result.Say("Can't escape!");
    Append(result, ExecuteEnemyAction());
    UpdateStateFromResult(result);
    return result;
}

BattleManager::TurnResult BattleManager::ExecuteEnemyAction() {
    TurnResult result = ExecuteMove(false, ChooseEnemyMove());
    ApplyEndOfTurn(result);
    return result;
}

BattleManager::TurnResult BattleManager::ExecuteEnemyMove() {
    if (m_EnemyPokemon->IsFainted() || m_PlayerPokemon->IsFainted()) return {};
    return ExecuteEnemyAction();
}

BattleManager::TurnResult BattleManager::ProcessEnemyTurn() {
    return ExecuteEnemyMove();
}

// ==========================================
// THROW POKEBALL
// ==========================================
BattleManager::TurnResult BattleManager::ThrowBall() {
    TurnResult result;

    if (!m_IsWildBattle) {
        result.Say("You can't catch a trainer's Pokemon!");
        return result;
    }

    if (TryCatchPokemon(m_EnemyPokemon, 1.0f)) {
        m_State = BattleState::BATTLE_WON;
        result.Say(m_EnemyPokemon->GetName() + " was caught!");
        result.enemyFainted = true; // Reuse this flag to signal "battle over"
    } else {
        result.Say(m_EnemyPokemon->GetName() + " broke free!");
        // Enemy gets a free attack after breaking out
        TurnResult enemyTurn = ExecuteEnemyMove();
        result.events.insert(result.events.end(), enemyTurn.events.begin(), enemyTurn.events.end());
        result.playerFainted = enemyTurn.playerFainted;
    }

    return result;
}

// ==========================================
// CATCH RATE FORMULA (simplified Gen 1)
// ==========================================
int BattleManager::CalculateCatchRate() {
    // Formula: (maxHP * 255 * 4) / (currentHP * catchRate)
    // Higher result = easier to catch
    int maxHP = m_EnemyPokemon->GetMaxHP();
    int currentHP = std::max(1, m_EnemyPokemon->GetCurrentHP());
    int baseCatchRate = std::max(1, m_EnemyPokemon->GetCatchRate());

    int catchValue = (maxHP * 255 * 4) / (currentHP * baseCatchRate);
    return std::min(catchValue, 255); // Cap at 255
}

bool BattleManager::TryCatchPokemon(std::shared_ptr<Pokemon> target, float ballMultiplier) {
    float maxHP = target->GetMaxHP();
    float currentHP = target->GetCurrentHP();
    int catchRate = target->GetCatchRate();

    // Sleeping or frozen Pokemon are easier to catch; other statuses a little.
    float statusBonus = 1.0f;
    switch (target->GetStatus()) {
        case StatusCondition::SLEEP:
        case StatusCondition::FREEZE:    statusBonus = 2.0f; break;
        case StatusCondition::POISON:
        case StatusCondition::BURN:
        case StatusCondition::PARALYSIS: statusBonus = 1.5f; break;
        default: break;
    }

    // The Gen 3/4 Catch Formula
    float hpFactor = ((3.0f * maxHP) - (2.0f * currentHP)) / (3.0f * maxHP);
    int finalCatchValue = static_cast<int>(hpFactor * catchRate * ballMultiplier * statusBonus);

    if (finalCatchValue >= 255) return true;

    int randomRoll = std::rand() % 256;
    return randomRoll <= finalCatchValue;
}


void BattleManager::UseItem(std::shared_ptr<Character> player,
                            std::shared_ptr<Pokemon> target,
                            const std::string& itemName) {
    // ==========================================
    // POKEBALL LOGIC (handled here, not by helper)
    // ==========================================
    if (ItemDatabase::IsBall(itemName)) {

        if (!m_IsWildBattle) {
            m_PendingEvents.push_back(BattleEvent::Message("You can't catch a trainer's Pokemon!"));
            return;
        }

        float multiplier = ItemDatabase::GetEffect(itemName).multiplier;

        if (TryCatchPokemon(m_EnemyPokemon, multiplier)) {
            m_State = BattleState::BATTLE_WON;
            m_PendingEvents.push_back(BattleEvent::Message(m_EnemyPokemon->GetName() + " was caught!"));
        } else {
            m_PendingEvents.push_back(BattleEvent::Message(m_EnemyPokemon->GetName() + " broke free!"));
            m_State = BattleState::EXECUTING_ENEMY_TURN;
        }
        return;
    }

    // ==========================================
    // ALL OTHER ITEMS – delegate to helper
    // ==========================================
    ItemHelper::UseResult used = ItemHelper::ApplyEffect(player, target, itemName);
    m_PendingEvents.push_back(BattleEvent::Message(used.message));
    const bool success = used.success;

    if (success && !used.levelsGained.empty()) {
        // Rare Candy and similar: same level-up text and move learning as EXP.
        int partyIndex = -1;
        if (target != m_PlayerPokemon) {
            auto& party = player->GetParty();
            auto it = std::find(party.begin(), party.end(), target);
            if (it != party.end()) partyIndex = static_cast<int>(it - party.begin());
        }
        for (auto& e : LevelUpEvents(*target, used.levelsGained, partyIndex))
            m_PendingEvents.push_back(std::move(e));
    }

    if (success) {
        // If the target is the active Pokémon, animate its HP bar
        if (target && target == m_PlayerPokemon) {
            m_PendingEvents.push_back(BattleEvent::Hp(true, target->GetCurrentHP()));
        }
        // In battle, using an item always costs a turn
        m_State = BattleState::EXECUTING_ENEMY_TURN;
    }
    // If not successful, we don't change state – the player can try something else
}

void BattleManager::SwitchPlayerPokemon(int partyIndex, std::shared_ptr<Character> player) {
    auto& party = player->GetParty();
    if (partyIndex < 0 || partyIndex >= static_cast<int>(party.size())) {
        m_PendingEvents.push_back(BattleEvent::Message("Invalid Pokémon!"));
        return;
    }

    auto newPokemon = party[partyIndex];
    if (newPokemon->IsFainted()) {
        m_PendingEvents.push_back(BattleEvent::Message(newPokemon->GetName() + " is unable to battle!"));
        return;
    }

    // Remember if the current active was fainted
    bool wasActiveFainted = m_PlayerPokemon->IsFainted();

    // Perform switch
    m_PlayerPokemon = newPokemon;
    m_PlayerPokemon->ResetStatStages();

    m_PendingEvents.push_back(BattleEvent::Message("Go! " + m_PlayerPokemon->GetName() + "!"));
    m_PendingEvents.push_back(BattleEvent::Hp(true, m_PlayerPokemon->GetCurrentHP()));

    // Determine next state
    if (!wasActiveFainted) {
        // If the previous was alive, enemy gets a free attack
        m_State = BattleState::EXECUTING_ENEMY_TURN;
    } else {
        // If it fainted, switch happens without enemy turn; back to action menu
        m_State = BattleState::SELECTING_ACTION;
    }
}

BattleEvents BattleManager::TakePendingEvents() {
    BattleEvents out;
    out.swap(m_PendingEvents);
    return out;
}
