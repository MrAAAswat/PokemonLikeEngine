#include "BattleManager.hpp"
#include "MoveDatabase.hpp"
#include "ItemHelper.hpp"
#include "ItemDatabase.hpp"
#include <sstream>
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
}

// ==========================================
// TYPE EFFECTIVENESS TABLE
// ==========================================
static float GetTypeEffectiveness(PokemonType attackType, PokemonType defenderType) {
    // Returns 0 (immune), 0.5 (not very effective), 1 (normal), 2 (super effective)
    // Only the non-1.0 matchups are listed — everything else defaults to 1.0

    using T = PokemonType;

    static const std::unordered_map<PokemonType,
        std::unordered_map<PokemonType, float>> chart = {
        { T::FIRE, {
            { T::GRASS, 2.0f }, { T::ICE, 2.0f }, { T::BUG, 2.0f },
            { T::FIRE, 0.5f },  { T::WATER, 0.5f }, { T::ROCK, 0.5f },
            { T::DRAGON, 0.5f }
        }},
        { T::WATER, {
            { T::FIRE, 2.0f }, { T::GROUND, 2.0f }, { T::ROCK, 2.0f },
            { T::WATER, 0.5f }, { T::GRASS, 0.5f }, { T::DRAGON, 0.5f }
        }},
        { T::GRASS, {
            { T::WATER, 2.0f }, { T::GROUND, 2.0f }, { T::ROCK, 2.0f },
            { T::FIRE, 0.5f }, { T::GRASS, 0.5f }, { T::POISON, 0.5f },
            { T::FLYING, 0.5f }, { T::BUG, 0.5f }, { T::DRAGON, 0.5f }
        }},
        { T::ELECTRIC, {
            { T::WATER, 2.0f }, { T::FLYING, 2.0f },
            { T::ELECTRIC, 0.5f }, { T::GRASS, 0.5f }, { T::DRAGON, 0.5f },
            { T::GROUND, 0.0f }
        }},
        { T::ICE, {
            { T::GRASS, 2.0f }, { T::GROUND, 2.0f },
            { T::FLYING, 2.0f }, { T::DRAGON, 2.0f },
            { T::FIRE, 0.5f }, { T::WATER, 0.5f }, { T::ICE, 0.5f }
        }},
        { T::FIGHTING, {
            { T::NORMAL, 2.0f }, { T::ICE, 2.0f }, { T::ROCK, 2.0f },
            { T::POISON, 0.5f }, { T::BUG, 0.5f }, { T::FLYING, 0.5f },
            { T::PSYCHIC, 0.5f },
            { T::GHOST, 0.0f }
        }},
        { T::POISON, {
            { T::GRASS, 2.0f }, { T::BUG, 2.0f },
            { T::POISON, 0.5f }, { T::GROUND, 0.5f },
            { T::ROCK, 0.5f }, { T::GHOST, 0.5f }
        }},
        { T::GROUND, {
            { T::FIRE, 2.0f }, { T::ELECTRIC, 2.0f }, { T::POISON, 2.0f },
            { T::ROCK, 2.0f },
            { T::GRASS, 0.5f }, { T::BUG, 0.5f },
            { T::FLYING, 0.0f }
        }},
        { T::FLYING, {
            { T::GRASS, 2.0f }, { T::FIGHTING, 2.0f }, { T::BUG, 2.0f },
            { T::ELECTRIC, 0.5f }, { T::ROCK, 0.5f }
        }},
        { T::PSYCHIC, {
            { T::FIGHTING, 2.0f }, { T::POISON, 2.0f },
            { T::PSYCHIC, 0.5f },
            { T::GHOST, 0.0f }
        }},
        { T::BUG, {
            { T::GRASS, 2.0f }, { T::POISON, 2.0f }, { T::PSYCHIC, 2.0f },
            { T::FIRE, 0.5f }, { T::FIGHTING, 0.5f }, { T::FLYING, 0.5f }
        }},
        { T::ROCK, {
            { T::FIRE, 2.0f }, { T::ICE, 2.0f },
            { T::FLYING, 2.0f }, { T::BUG, 2.0f },
            { T::FIGHTING, 0.5f }, { T::GROUND, 0.5f }
        }},
        { T::GHOST, {
            { T::GHOST, 2.0f },
            { T::PSYCHIC, 0.0f },
            { T::NORMAL, 0.0f }
        }},
        { T::DRAGON, {
            { T::DRAGON, 2.0f }
        }}
    };

    auto outer = chart.find(attackType);
    if (outer == chart.end()) return 1.0f;

    auto inner = outer->second.find(defenderType);
    if (inner == outer->second.end()) return 1.0f;

    return inner->second;
}

// ==========================================
// HELPERS
// ==========================================
static float TotalEffectiveness(PokemonType moveType, const Pokemon& defender) {
    float e = GetTypeEffectiveness(moveType, defender.GetType1());
    if (defender.GetType2() != PokemonType::NONE) {
        e *= GetTypeEffectiveness(moveType, defender.GetType2());
    }
    return e;
}

static bool HasType(const Pokemon& p, PokemonType t) {
    return p.GetType1() == t || p.GetType2() == t;
}

static bool Chance(int percent) {
    return (rand() % 100) < percent;
}

static std::string SyncTag(bool playerSide, int hp) {
    return std::string(playerSide ? "[SYNC_PLAYER]" : "[SYNC_ENEMY]") + std::to_string(hp);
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

    // 1. Pick correct attack/defense stats based on move category
    int atk = (move.category == MoveCategory::PHYSICAL)
              ? attacker->GetAttack()
              : attacker->GetSpecialAttack();

    int def = (move.category == MoveCategory::PHYSICAL)
              ? defender->GetDefense()
              : defender->GetSpecialDefense();
    def = std::max(1, def);

    // 2. Gen 1 damage formula
    float base = ((2.0f * attacker->GetLevel() / 5.0f) + 2.0f)
                 * move.power * ((float)atk / (float)def)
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
static bool AccuracyCheck(int moveAccuracy) {
    if (moveAccuracy <= 0) return true;   // 0 = never misses (Swift, self-targeting moves)
    return (rand() % 100) < moveAccuracy;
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
            result.message = "Choose a move!";
            break;

        case Action::RUN:
            if (m_IsWildBattle) {
                // Simple run formula — always succeeds for now
                m_State = BattleState::BATTLE_WON;
                result.message = "Got away safely!";
            } else {
                result.message = "Can't escape from a trainer battle!";
            }
            break;

        case Action::BAG:
            result.message = "Choose an item!";
            // BattleUI handles switching to bag screen
            break;

        case Action::POKEMON:
            result.message = "Choose a Pokemon!";
            // BattleUI handles switching to party screen
            break;
    }

    return result;
}

// ==========================================
// SPEED & STATE
// ==========================================
int BattleManager::EffectiveSpeed(const Pokemon& pokemon) const {
    int speed = pokemon.GetSpeed();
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
    if (!from.message.empty()) {
        if (!into.message.empty()) into.message += "\n";
        into.message += from.message;
    }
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
        result.message = m_PlayerPokemon->GetName() + " has no moves left!";
    } else if (moveIndex < 0 || moveIndex >= (int)moves.size()) {
        result.message = "No move in that slot!";
        return result;
    } else if (m_PlayerPokemon->GetMovePP(moveIndex) <= 0) {
        result.message = "There's no PP left for this move!";
        return result;
    }

    // --- SPEED CHECK: faster Pokemon attacks first ---
    bool playerGoesFirst = EffectiveSpeed(*m_PlayerPokemon) >= EffectiveSpeed(*m_EnemyPokemon);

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
bool BattleManager::CanAct(Pokemon& pokemon, std::string& msg) {
    const std::string name = pokemon.GetName();

    switch (pokemon.GetStatus()) {
        case StatusCondition::SLEEP:
            if (pokemon.GetSleepTurns() > 0) {
                pokemon.SetSleepTurns(pokemon.GetSleepTurns() - 1);
                msg += name + " is fast asleep.";
                return false;
            }
            pokemon.CureStatus();
            msg += name + " woke up!\n";
            return true;

        case StatusCondition::FREEZE:
            if (Chance(20)) {
                pokemon.CureStatus();
                msg += name + " thawed out!\n";
                return true;
            }
            msg += name + " is frozen solid!";
            return false;

        case StatusCondition::PARALYSIS:
            if (Chance(25)) {
                msg += name + " is paralyzed! It can't move!";
                return false;
            }
            return true;

        default:
            return true;
    }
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
        result.message += "\n" + text;
        result.message += "\n" + SyncTag(playerSide, p.GetCurrentHP());
        if (p.IsFainted()) HandleFaint(playerSide, result);
    }
}

// ==========================================
// FAINTING & EXPERIENCE
// ==========================================
void BattleManager::HandleFaint(bool playerSide, TurnResult& result) {
    Pokemon& p = playerSide ? *m_PlayerPokemon : *m_EnemyPokemon;
    result.message += "\n" + p.GetName() + " fainted!";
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
    result.message += "\n" + player.GetName() + " gained " + std::to_string(exp) + " EXP!";
    result.message += LevelUpMessages(player, player.GainExp(exp));
}

std::string BattleManager::LevelUpMessages(Pokemon& pokemon, const std::vector<int>& levels, int partyIndex) {
    std::string text;
    for (int level : levels) {
        text += "\n[LEVEL_UP]";
        text += "\n" + pokemon.GetName() + " grew to Lv. " + std::to_string(level) + "!";

        for (const std::string& move : PokemonDatabase::GetMovesLearnedAt(pokemon.GetName(), level)) {
            if (pokemon.KnowsMove(move)) continue;
            if (pokemon.LearnMove(move)) {
                text += "\n" + pokemon.GetName() + " learned " + move + "!";
            } else {
                // Four moves already: BattleUI asks which one to forget.
                // "[LEARN_MOVE]<partyIndex>|<move>" for a benched Pokemon.
                text += "\n[LEARN_MOVE]";
                if (partyIndex >= 0) text += std::to_string(partyIndex) + "|";
                text += move;
            }
        }
    }
    return text;
}

// ==========================================
// EXECUTE ONE MOVE (shared by player and enemy)
// ==========================================
BattleManager::TurnResult BattleManager::ExecuteMove(bool attackerIsPlayer, int moveIndex) {
    TurnResult result;
    Pokemon& attacker = attackerIsPlayer ? *m_PlayerPokemon : *m_EnemyPokemon;
    Pokemon& defender = attackerIsPlayer ? *m_EnemyPokemon  : *m_PlayerPokemon;
    const std::string target = attackerIsPlayer ? "TARGET_ENEMY" : "TARGET_PLAYER";

    // 1. Sleep / freeze / paralysis may stop the move
    std::string pre;
    if (!CanAct(attacker, pre)) {
        result.message = pre;
        return result;
    }

    const bool struggle = moveIndex < 0;
    const std::string moveName = struggle ? STRUGGLE_MOVE : attacker.GetMoves()[moveIndex];
    const MoveData& move = MoveDatabase::GetMove(moveName);
    if (!struggle) attacker.UseMovePP(moveIndex);
    if (!attackerIsPlayer) m_LastEnemyMove = moveName;

    // 2. "used" text comes first
    result.message = pre + attacker.GetName() + " used " + moveName + "!";

    // 3. Accuracy Check
    if (!AccuracyCheck(move.accuracy)) {
        result.message += "\n" + attacker.GetName() + "'s attack missed!";
        return result;
    }

    // 4. Animation tag (after text, before damage) — BattleManager owns the tag
    result.message += "\n[ANIM:" + move.animation_key + ":" + target + "]";

    // 5. Status moves: apply their effect and stop
    if (move.category == MoveCategory::STATUS) {
        if (move.effect != StatusCondition::NONE) {
            std::string statusMsg = TryInflictStatus(defender, move, true);
            if (!statusMsg.empty()) result.message += "\n" + statusMsg;
        }
        return result;
    }

    // 6. Damage Calculation & Application
    int damage = CalculateDamage(&attacker, &defender, moveName);
    defender.TakeDamage(damage);
    result.message += "\n" + SyncTag(!attackerIsPlayer, defender.GetCurrentHP());

    // 7. Effectiveness
    std::string effMsg = EffectivenessMessage(move.type, &defender);
    if (!effMsg.empty()) result.message += "\n" + effMsg;

    // 8. Secondary effects
    if (damage > 0 && !defender.IsFainted()) {
        if (defender.GetStatus() == StatusCondition::FREEZE && move.type == PokemonType::FIRE) {
            defender.CureStatus();
            result.message += "\n" + defender.GetName() + " thawed out!";
        } else if (move.effect != StatusCondition::NONE && Chance(move.effectChance)) {
            std::string statusMsg = TryInflictStatus(defender, move, false);
            if (!statusMsg.empty()) result.message += "\n" + statusMsg;
        }
    }

    // 9. Struggle recoil: a quarter of the user's max HP
    if (struggle && damage > 0) {
        attacker.TakeDamage(std::max(1, attacker.GetMaxHP() / 4));
        result.message += "\n" + attacker.GetName() + " is damaged by recoil!";
        result.message += "\n" + SyncTag(attackerIsPlayer, attacker.GetCurrentHP());
    }

    // 10. Faint Check
    if (defender.IsFainted()) HandleFaint(!attackerIsPlayer, result);
    if (attacker.IsFainted()) HandleFaint(attackerIsPlayer, result);

    return result;
}

// ==========================================
// ENEMY TURN
// ==========================================
int BattleManager::ChooseEnemyMove() const {
    // Random choice among moves with PP left; Struggle (-1) if there are none.
    std::vector<int> usable;
    for (int i = 0; i < (int)m_EnemyPokemon->GetMoves().size(); ++i) {
        if (m_EnemyPokemon->GetMovePP(i) > 0) usable.push_back(i);
    }
    if (usable.empty()) return -1;
    return usable[rand() % usable.size()];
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
        result.message = "You can't catch a trainer's Pokemon!";
        return result;
    }

    if (TryCatchPokemon(m_EnemyPokemon, 1.0f)) {
        m_State = BattleState::BATTLE_WON;
        result.message = m_EnemyPokemon->GetName() + " was caught!";
        result.enemyFainted = true; // Reuse this flag to signal "battle over"
    } else {
        result.message = m_EnemyPokemon->GetName() + " broke free!";
        // Enemy gets a free attack after breaking out
        TurnResult enemyTurn = ExecuteEnemyMove();
        result.message += "\n" + enemyTurn.message;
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
            m_MessageQueue.push("You can't catch a trainer's Pokemon!");
            return;
        }

        float multiplier = ItemDatabase::GetEffect(itemName).multiplier;

        if (TryCatchPokemon(m_EnemyPokemon, multiplier)) {
            m_State = BattleState::BATTLE_WON;
            m_MessageQueue.push(m_EnemyPokemon->GetName() + " was caught!");
        } else {
            m_MessageQueue.push(m_EnemyPokemon->GetName() + " broke free!");
            m_State = BattleState::EXECUTING_ENEMY_TURN;
        }
        return;
    }

    // ==========================================
    // ALL OTHER ITEMS – delegate to helper
    // ==========================================
    ItemHelper::UseResult used = ItemHelper::ApplyEffect(player, target, itemName);
    m_MessageQueue.push(used.message);
    const bool success = used.success;

    if (success && !used.levelsGained.empty()) {
        // Rare Candy and similar: same level-up text and move learning as EXP.
        int partyIndex = -1;
        if (target != m_PlayerPokemon) {
            auto& party = player->GetParty();
            auto it = std::find(party.begin(), party.end(), target);
            if (it != party.end()) partyIndex = static_cast<int>(it - party.begin());
        }
        std::string text = LevelUpMessages(*target, used.levelsGained, partyIndex);
        std::stringstream ss(text);
        std::string line;
        while (std::getline(ss, line, '\n')) {
            if (!line.empty()) m_MessageQueue.push(line);
        }
    }

    if (success) {
        // If the target is the active Pokémon, push a sync tag for HP update
        if (target && target == m_PlayerPokemon) {
            m_MessageQueue.push("[SYNC_PLAYER]" + std::to_string(target->GetCurrentHP()));
        }
        // In battle, using an item always costs a turn
        m_State = BattleState::EXECUTING_ENEMY_TURN;
    }
    // If not successful, we don't change state – the player can try something else
}

void BattleManager::SwitchPlayerPokemon(int partyIndex, std::shared_ptr<Character> player) {
    auto& party = player->GetParty();
    if (partyIndex < 0 || partyIndex >= static_cast<int>(party.size())) {
        m_MessageQueue.push("Invalid Pokémon!");
        return;
    }

    auto newPokemon = party[partyIndex];
    if (newPokemon->IsFainted()) {
        m_MessageQueue.push(newPokemon->GetName() + " is unable to battle!");
        return;
    }

    // Remember if the current active was fainted
    bool wasActiveFainted = m_PlayerPokemon->IsFainted();

    // Perform switch
    m_PlayerPokemon = newPokemon;

    // Push messages
    m_MessageQueue.push("Go! " + m_PlayerPokemon->GetName() + "!");
    m_MessageQueue.push("[SYNC_PLAYER]" + std::to_string(m_PlayerPokemon->GetCurrentHP()));

    // Determine next state
    if (!wasActiveFainted) {
        // If the previous was alive, enemy gets a free attack
        m_State = BattleState::EXECUTING_ENEMY_TURN;
    } else {
        // If it fainted, switch happens without enemy turn; back to action menu
        m_State = BattleState::SELECTING_ACTION;
    }
}
