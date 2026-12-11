#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <array>

// 1. Define all the possible Types!
enum class PokemonType {
    NONE, // Used if a Pokemon only has one type
    NORMAL, FIRE, WATER, GRASS, ELECTRIC, ICE, FIGHTING,
    POISON, GROUND, FLYING, PSYCHIC, BUG, ROCK, GHOST, DRAGON, DARK, FAIRY, STEEL
};

enum class StatusCondition {
    NONE,
    POISON,
    BURN,
    PARALYSIS,
    SLEEP,
    FREEZE
};

// Stats that moves can raise or lower during a battle (stages -6..+6).
enum class BattleStat { ATTACK, DEFENSE, SP_ATTACK, SP_DEFENSE, SPEED, ACCURACY, EVASION };
constexpr int BATTLE_STAT_COUNT = 7;

// Species base stats. Actual stats are derived from these and the level.
struct BaseStats {
    int hp = 0, attack = 0, defense = 0, spAttack = 0, spDefense = 0, speed = 0;
};

class Pokemon {
public:
    static constexpr int MAX_LEVEL = 100;
    static constexpr int MAX_MOVES = 4;

    // Legacy constructor: the stats passed in are used as-is and only grow by a
    // flat amount on level-up. Prefer PokemonDatabase::CreatePokemon, which sets
    // base stats so the real stat formula is used.
    Pokemon(const std::string& name, int level, PokemonType type1, PokemonType type2,
            int maxHP, int attack, int defense, int spAttack, int spDefense, int speed, int catchRate)
        : m_Name(name), m_Level(level), m_Type1(type1), m_Type2(type2),
          m_MaxHP(maxHP), m_CurrentHP(maxHP), m_Attack(attack), m_Defense(defense),
          m_SpecialAttack(spAttack), m_SpecialDefense(spDefense), m_Speed(speed),
          m_CurrentExp(0), m_ExpToNextLevel(ExpToNextLevel(level)), m_BaseCatchRate(catchRate){}

    // --- Core Getters ---
    std::string GetName() const { return m_Name; }
    int GetLevel() const { return m_Level; }
    PokemonType GetType1() const { return m_Type1; }
    PokemonType GetType2() const { return m_Type2; }

    StatusCondition GetStatus() const { return m_Status; }
    void SetStatus(StatusCondition status);
    void CureStatus() { SetStatus(StatusCondition::NONE); }
    int  GetSleepTurns() const { return m_SleepTurns; }
    void SetSleepTurns(int turns) { m_SleepTurns = std::max(0, turns); }
    static std::string GetStatusAbbrev(StatusCondition status);
    // "POISON", "BURN", ... -> StatusCondition. Unknown or "NONE" -> NONE.
    static StatusCondition StatusFromString(const std::string& name);


    // --- Stat Getters ---
    int GetCurrentHP() const { return m_CurrentHP; }
    int GetMaxHP() const { return m_MaxHP; }
    int GetAttack() const { return m_Attack; }
    int GetSpecialAttack() const { return m_SpecialAttack; }
    int GetDefense() const { return m_Defense; }
    int GetSpecialDefense() const { return m_SpecialDefense; }
    int GetSpeed() const { return m_Speed; }
    int GetCurrentExp() const { return m_CurrentExp; }
    int GetExpToNextLevel() const { return m_ExpToNextLevel; }
    void SetCurrentHP(int hp) { m_CurrentHP = std::clamp(hp, 0, m_MaxHP); }
    void SetCurrentExp(int exp) { m_CurrentExp = std::clamp(exp, 0, std::max(0, m_ExpToNextLevel - 1)); }
    int GetCatchRate() const { return m_BaseCatchRate; }

    // --- Battle stat stages (not saved; reset when a Pokemon enters battle) ---
    static constexpr int MAX_STAT_STAGE = 6;
    int GetStatStage(BattleStat stat) const { return m_StatStages[static_cast<int>(stat)]; }
    // Adds `delta` stages, clamped to -6..+6. Returns how many stages actually changed.
    int ChangeStatStage(BattleStat stat, int delta);
    void ResetStatStages() { m_StatStages.fill(0); }

    // --- Level-based stats ---
    // Sets the species base stats and recalculates the actual stats from them.
    void SetBaseStats(const BaseStats& base);
    bool HasBaseStats() const { return m_HasBaseStats; }
    // Applies the stat formula for the current level. Damage already taken is kept.
    void RecalculateStats();
    // Changes species (evolution): name, types, base stats and catch rate.
    void SetSpecies(const std::string& name, PokemonType type1, PokemonType type2,
                    const BaseStats& base, int catchRate);

    // EXP needed to go from `level` to `level + 1` (cubic "medium fast" curve).
    static int ExpToNextLevel(int level);

    // --- Item & Ball Getters/Setters ---
    std::string GetHeldItem() const { return m_HeldItem; }
    void SetHeldItem(const std::string& itemName) { m_HeldItem = itemName; }

    std::string GetCaughtBall() const { return m_CaughtBall; }
    void SetCaughtBall(const std::string& ballName) { m_CaughtBall = ballName; }

    // Adds EXP and returns every level reached, in order (empty if none).
    std::vector<int> GainExp(int amount);

    // True after a level-up until the evolution check has run.
    bool CanEvolve() const { return m_EvolutionCheckPending; }
    void ClearEvolutionCheck() { m_EvolutionCheckPending = false; }

    // --- Moves & PP ---
    std::vector<std::string> GetMoves() const { return m_Moves; }
    bool KnowsMove(const std::string& moveName) const;
    // Learns a move with full PP. Fails if it is already known or 4 moves are known.
    bool LearnMove(const std::string& moveName);
    // Replaces the move in `slot` with a new one at full PP. Returns the forgotten move.
    std::string ReplaceMove(int slot, const std::string& moveName);
    int  GetMovePP(int slot) const;
    int  GetMoveMaxPP(int slot) const;
    void SetMovePP(int slot, int pp);
    bool UseMovePP(int slot);            // false if the slot has no PP left
    bool HasUsableMove() const;          // any move with PP left
    void RestorePP();

    bool IsFainted() const;
    void TakeDamage(int damage);
    void Heal(int amount);
    // Pokemon Center: full HP, full PP, no status.
    void FullRestore();

    // --- New UI & String Helpers (Implemented in Pokemon.cpp) ---
    static std::string GetTypeName(PokemonType type);
    std::string GetTypeString() const;
    std::string GetSummary() const;
    bool IsPoisoned() const { return m_Status == StatusCondition::POISON; }
    void CurePoison() { if (m_Status == StatusCondition::POISON) m_Status = StatusCondition::NONE; }

    void ClearMoves();

private:
    std::array<int, BATTLE_STAT_COUNT> m_StatStages{};
    std::string m_Name;
    int m_Level;

    // Types
    PokemonType m_Type1;
    PokemonType m_Type2;

    // Core Stats (Arranged to match the constructor exactly!)
    int m_MaxHP;
    int m_CurrentHP;
    int m_Attack;
    int m_Defense;
    int m_SpecialAttack;
    int m_SpecialDefense;
    int m_Speed;

    BaseStats m_Base;
    bool m_HasBaseStats = false;

    // Experience
    int m_CurrentExp;      // EXP earned towards the next level
    int m_ExpToNextLevel;
    bool m_EvolutionCheckPending = false;

    //how easy it is to catch
    int m_BaseCatchRate;
    std::string m_HeldItem = "";
    std::string m_CaughtBall = "";

    // Moves (Max 4) and their remaining PP, index-aligned
    std::vector<std::string> m_Moves;
    std::vector<int> m_MovePP;

    StatusCondition m_Status = StatusCondition::NONE;
    int m_SleepTurns = 0;

    // Helper method for leveling up (Moved to Pokemon.cpp)
    void LevelUp();

};
