#pragma once
#include "Pokemon.hpp"
#include "Character.hpp"
#include <memory>
#include <string>
#include <vector>
#include <queue>

struct MoveData;

// Battle messages are plain text lines. Lines starting with '[' are tags for BattleUI:
//   [ANIM:<key>:TARGET_ENEMY|TARGET_PLAYER]  play a move animation
//   [SYNC_ENEMY]<hp> / [SYNC_PLAYER]<hp>     animate an HP bar to <hp>
//   [LEVEL_UP]                               the player's Pokemon gained a level
//   [LEARN_MOVE]<move>                       ask the player which move to forget
class BattleManager {
public:
    enum class BattleState {
        SELECTING_ACTION,
        SELECTING_MOVE,
        EXECUTING_PLAYER_TURN,
        EXECUTING_ENEMY_TURN,
        SHOWING_MESSAGE,
        BATTLE_WON,
        BATTLE_LOST,
        CATCHING,
        BATTLE_ESCAPED
    };

    enum class Action { FIGHT, BAG, POKEMON, RUN };

    struct TurnResult {
        std::string message;
        bool playerFainted = false;
        bool enemyFainted = false;
        int expGained = 0;
    };

    BattleManager(std::shared_ptr<Pokemon> playerPokemon,
                  std::shared_ptr<Pokemon> enemyPokemon,
                  bool isWildBattle);

    // State queries
    BattleState GetState() const { return m_State; }
    void SetState(BattleState state) { m_State = state; }
    // Swaps in another party member. Sending one out after the active Pokemon
    // fainted resumes the battle (BATTLE_LOST only means "active one fainted"
    // until the party is checked by BattleUI).
    void SetPlayerPokemon(std::shared_ptr<Pokemon> newPokemon) {
        m_PlayerPokemon = newPokemon;
        if (m_State == BattleState::BATTLE_LOST && m_PlayerPokemon && !m_PlayerPokemon->IsFainted())
            m_State = BattleState::SELECTING_ACTION;
    }

    std::shared_ptr<Pokemon> GetPlayerPokemon() { return m_PlayerPokemon; }
    std::shared_ptr<Pokemon> GetEnemyPokemon()  { return m_EnemyPokemon; }
    bool IsWildBattle() const { return m_IsWildBattle; }

    // Player input handlers
    TurnResult SelectAction(Action action);
    // Plays a full turn with the move in `moveIndex`. If the Pokemon has no PP
    // left in any move it uses Struggle, whatever the index.
    TurnResult SelectMove(int moveIndex);
    TurnResult ThrowBall();
    // Wild battles only. Success sets BATTLE_ESCAPED; a failed attempt costs
    // the turn and the enemy attacks. Each attempt raises the odds.
    TurnResult TryEscape();

    // Index of the move the enemy will use, or -1 for Struggle. Wild Pokemon
    // choose at random; trainers choose the highest ExpectedDamageScore.
    int ChooseEnemyMove() const;
    // power x STAB x type effectiveness x accuracy x (attack / defense).
    // 0 for status moves and moves without base power.
    static float ExpectedDamageScore(const Pokemon& attacker, const Pokemon& defender,
                                     const std::string& moveName);

    // Item and catch logic
    void UseItem(std::shared_ptr<Character> player,
                 std::shared_ptr<Pokemon> target,
                 const std::string& itemName);
    int CalculateCatchRate();
    bool TryCatchPokemon(std::shared_ptr<Pokemon> target, float ballMultiplier);

    // Enemy acts on its own (after the player used an item, switched or threw
    // a ball), followed by end-of-turn effects such as poison damage.
    TurnResult ExecuteEnemyMove();
    TurnResult ProcessEnemyTurn();
    std::string GetLastEnemyMove() const { return m_LastEnemyMove; }

    // Battle end checks
    bool IsFinished() const {
        return m_State == BattleState::BATTLE_WON ||
               m_State == BattleState::BATTLE_LOST;
    }
    bool PlayerWon() const {
        return m_State == BattleState::BATTLE_WON;
    }

    // Message queue for UI
    std::queue<std::string> m_MessageQueue;
    void ClearMessageQueue() {
        while (!m_MessageQueue.empty()) m_MessageQueue.pop();
    }

    // Text for levels just reached by `pokemon` (battle or field): a [LEVEL_UP]
    // tag and "grew to" line per level, moves learned, and a [LEARN_MOVE] tag
    // when it already knows 4 moves. `partyIndex` (>= 0) names which party
    // member must choose; -1 means the active battler.
    static std::string LevelUpMessages(Pokemon& pokemon, const std::vector<int>& levels, int partyIndex = -1);

    // Switch Pokémon
    void SwitchPlayerPokemon(int partyIndex, std::shared_ptr<Character> player);

private:
    bool m_IsWildBattle;
    bool m_ExpAwarded = false;
    int  m_EscapeAttempts = 0;
    std::string m_LastEnemyMove;
    std::shared_ptr<Pokemon> m_PlayerPokemon;
    std::shared_ptr<Pokemon> m_EnemyPokemon;
    BattleState m_State = BattleState::SELECTING_ACTION;

    // One move by one side. moveIndex < 0 means Struggle.
    TurnResult ExecuteMove(bool attackerIsPlayer, int moveIndex);
    TurnResult ExecuteEnemyAction();
    // Sleep, freeze and paralysis checks. Appends lines to `msg`.
    bool CanAct(Pokemon& pokemon, std::string& msg);
    // Returns the message for the status being applied, or "" if nothing happened.
    std::string TryInflictStatus(Pokemon& target, const MoveData& move, bool isStatusMove);
    // Poison and burn damage at the end of the turn.
    void ApplyEndOfTurn(TurnResult& result);
    void HandleFaint(bool playerSide, TurnResult& result);
    void AwardExp(TurnResult& result);
    int  EffectiveSpeed(const Pokemon& pokemon) const;
    void UpdateStateFromResult(const TurnResult& result);
    int CalculateDamage(Pokemon* attacker, Pokemon* defender,
                        const std::string& moveName);
};
