#include "Pokemon.hpp"
#include "MoveDatabase.hpp"
#include <stdexcept>

// ==========================================
// STATS & EXPERIENCE
// ==========================================

// Main-series stat formula with no IVs/EVs:
//   HP    = floor(2 * Base * Level / 100) + Level + 10
//   Other = floor(2 * Base * Level / 100) + 5
static int CalcHP(int base, int level)   { return (2 * base * level) / 100 + level + 10; }
static int CalcStat(int base, int level) { return (2 * base * level) / 100 + 5; }

int Pokemon::ExpToNextLevel(int level) {
    // Medium-fast curve: total EXP for level L is L^3, so the step is (L+1)^3 - L^3.
    level = std::clamp(level, 1, MAX_LEVEL);
    return 3 * level * level + 3 * level + 1;
}

int Pokemon::ChangeStatStage(BattleStat stat, int delta) {
    int& stage = m_StatStages[static_cast<int>(stat)];
    const int before = stage;
    stage = std::clamp(stage + delta, -MAX_STAT_STAGE, MAX_STAT_STAGE);
    return stage - before;
}

void Pokemon::SetBaseStats(const BaseStats& base) {
    m_Base = base;
    m_HasBaseStats = true;
    RecalculateStats();
}

void Pokemon::RecalculateStats() {
    if (!m_HasBaseStats) return;

    int oldMax = m_MaxHP;
    m_MaxHP          = CalcHP(m_Base.hp, m_Level);
    m_Attack         = CalcStat(m_Base.attack, m_Level);
    m_Defense        = CalcStat(m_Base.defense, m_Level);
    m_SpecialAttack  = CalcStat(m_Base.spAttack, m_Level);
    m_SpecialDefense = CalcStat(m_Base.spDefense, m_Level);
    m_Speed          = CalcStat(m_Base.speed, m_Level);

    // Keep the damage already taken: a fainted Pokemon stays fainted,
    // otherwise current HP rises by however much max HP rose.
    if (m_CurrentHP > 0) {
        m_CurrentHP = std::clamp(m_CurrentHP + (m_MaxHP - oldMax), 1, m_MaxHP);
    }
}

void Pokemon::SetSpecies(const std::string& name, PokemonType type1, PokemonType type2,
                         const BaseStats& base, int catchRate) {
    m_Name = name;
    m_Type1 = type1;
    m_Type2 = type2;
    m_BaseCatchRate = catchRate;
    SetBaseStats(base);
}

std::vector<int> Pokemon::GainExp(int amount) {
    std::vector<int> levelsReached;
    if (amount <= 0 || m_Level >= MAX_LEVEL) return levelsReached;

    m_CurrentExp += amount;
    // Handle multiple level-ups from a single exp gain
    while (m_Level < MAX_LEVEL && m_CurrentExp >= m_ExpToNextLevel) {
        LevelUp();
        levelsReached.push_back(m_Level);
    }
    if (m_Level >= MAX_LEVEL) m_CurrentExp = 0;
    return levelsReached;
}

void Pokemon::LevelUp() {
    m_CurrentExp -= m_ExpToNextLevel;
    m_Level++;
    m_ExpToNextLevel = ExpToNextLevel(m_Level);
    m_EvolutionCheckPending = true;

    if (m_HasBaseStats) {
        RecalculateStats();
        return;
    }

    // Legacy Pokemon without species data: flat growth.
    m_MaxHP          += 2;
    m_CurrentHP       = std::min(m_CurrentHP + 2, m_MaxHP);
    m_Attack         += 1;
    m_Defense        += 1;
    m_SpecialAttack  += 1;
    m_SpecialDefense += 1;
    m_Speed          += 1;
}

// ==========================================
// MOVES & PP
// ==========================================

static int MaxPPFor(const std::string& moveName) {
    if (!MoveDatabase::HasMove(moveName)) return 0;
    return MoveDatabase::GetMove(moveName).maxPP;
}

bool Pokemon::KnowsMove(const std::string& moveName) const {
    return std::find(m_Moves.begin(), m_Moves.end(), moveName) != m_Moves.end();
}

bool Pokemon::LearnMove(const std::string& moveName) {
    if (m_Moves.size() >= MAX_MOVES || KnowsMove(moveName)) return false;
    m_Moves.push_back(moveName);
    m_MovePP.push_back(MaxPPFor(moveName));
    return true;
}

std::string Pokemon::ReplaceMove(int slot, const std::string& moveName) {
    if (slot < 0 || slot >= static_cast<int>(m_Moves.size())) return "";
    std::string forgotten = m_Moves[slot];
    m_Moves[slot] = moveName;
    m_MovePP[slot] = MaxPPFor(moveName);
    return forgotten;
}

int Pokemon::GetMovePP(int slot) const {
    if (slot < 0 || slot >= static_cast<int>(m_MovePP.size())) return 0;
    return m_MovePP[slot];
}

int Pokemon::GetMoveMaxPP(int slot) const {
    if (slot < 0 || slot >= static_cast<int>(m_Moves.size())) return 0;
    return MaxPPFor(m_Moves[slot]);
}

void Pokemon::SetMovePP(int slot, int pp) {
    if (slot < 0 || slot >= static_cast<int>(m_MovePP.size())) return;
    m_MovePP[slot] = std::clamp(pp, 0, GetMoveMaxPP(slot));
}

bool Pokemon::UseMovePP(int slot) {
    if (slot < 0 || slot >= static_cast<int>(m_MovePP.size())) return false;
    if (m_MovePP[slot] <= 0) return false;
    m_MovePP[slot]--;
    return true;
}

bool Pokemon::HasUsableMove() const {
    for (int pp : m_MovePP)
        if (pp > 0) return true;
    return false;
}

void Pokemon::RestorePP() {
    for (size_t i = 0; i < m_Moves.size(); ++i)
        m_MovePP[i] = MaxPPFor(m_Moves[i]);
}

void Pokemon::ClearMoves() {
    m_Moves.clear();
    m_MovePP.clear();
}

// ==========================================
// HP & STATUS
// ==========================================

bool Pokemon::IsFainted() const {
    return m_CurrentHP <= 0;
}

void Pokemon::TakeDamage(int damage) {
    if (damage < 0) return; // Ignore negative damage
    m_CurrentHP -= damage;
    if (m_CurrentHP < 0) m_CurrentHP = 0;
}

void Pokemon::Heal(int amount) {
    if (amount < 0) return; // Ignore negative healing
    m_CurrentHP += amount;
    if (m_CurrentHP > m_MaxHP) m_CurrentHP = m_MaxHP;
}

void Pokemon::FullRestore() {
    m_CurrentHP = m_MaxHP;
    CureStatus();
    RestorePP();
}

void Pokemon::SetStatus(StatusCondition status) {
    m_Status = status;
    if (status != StatusCondition::SLEEP) m_SleepTurns = 0;
}

StatusCondition Pokemon::StatusFromString(const std::string& name) {
    if (name == "POISON")    return StatusCondition::POISON;
    if (name == "BURN")      return StatusCondition::BURN;
    if (name == "PARALYSIS") return StatusCondition::PARALYSIS;
    if (name == "SLEEP")     return StatusCondition::SLEEP;
    if (name == "FREEZE")    return StatusCondition::FREEZE;
    return StatusCondition::NONE;
}

std::string Pokemon::GetStatusAbbrev(StatusCondition status) {
    switch (status) {
        case StatusCondition::POISON:    return "PSN";
        case StatusCondition::BURN:      return "BRN";
        case StatusCondition::PARALYSIS: return "PAR";
        case StatusCondition::SLEEP:     return "SLP";
        case StatusCondition::FREEZE:    return "FRZ";
        default:                         return "";
    }
}

// ==========================================
// STRINGS
// ==========================================

std::string Pokemon::GetTypeName(PokemonType type) {
    switch (type) {
        case PokemonType::NONE:     return "";
        case PokemonType::NORMAL:   return "Normal";
        case PokemonType::FIRE:     return "Fire";
        case PokemonType::WATER:    return "Water";
        case PokemonType::GRASS:    return "Grass";
        case PokemonType::ELECTRIC: return "Electric";
        case PokemonType::ICE:      return "Ice";
        case PokemonType::FIGHTING: return "Fighting";
        case PokemonType::POISON:   return "Poison";
        case PokemonType::GROUND:   return "Ground";
        case PokemonType::FLYING:   return "Flying";
        case PokemonType::PSYCHIC:  return "Psychic";
        case PokemonType::BUG:      return "Bug";
        case PokemonType::ROCK:     return "Rock";
        case PokemonType::GHOST:    return "Ghost";
        case PokemonType::DRAGON:   return "Dragon";
        case PokemonType::DARK:     return "Dark";
        case PokemonType::FAIRY:    return "Fairy";
        case PokemonType::STEEL:    return "Steel";
        default:                    return "Unknown";
    }
}

std::string Pokemon::GetTypeString() const {
    std::string result = GetTypeName(m_Type1);
    if (m_Type2 != PokemonType::NONE) {
        result += " / " + GetTypeName(m_Type2);
    }
    return result;
}

std::string Pokemon::GetSummary() const {
    std::string summary = m_Name
        + "  Lv." + std::to_string(m_Level)
        + "  [" + GetTypeString() + "]\n"
        + "HP: " + std::to_string(m_CurrentHP)
        + "/" + std::to_string(m_MaxHP) + "\n"
        + "ATK:" + std::to_string(m_Attack)
        + " DEF:" + std::to_string(m_Defense)
        + " SPD:" + std::to_string(m_Speed) + "\n"
        + "EXP: " + std::to_string(m_CurrentExp)
        + "/" + std::to_string(m_ExpToNextLevel) + "\n";

    if (m_Status != StatusCondition::NONE) {
        summary += "Status: " + GetStatusAbbrev(m_Status) + "\n";
    }

    // --- NEW: Append the item and ball info to the summary! ---
    if (!m_HeldItem.empty()) {
        summary += "Held Item: " + m_HeldItem + "\n";
    }
    if (!m_CaughtBall.empty()) {
        summary += "Caught in: " + m_CaughtBall;
    } else {
        summary += "Status: Wild";
    }

    return summary;
}
