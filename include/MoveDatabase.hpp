#pragma once

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "Pokemon.hpp" // Assuming this is where PokemonType is defined

// Defines how the move calculates damage
enum class MoveCategory {
    PHYSICAL, // Uses Attacker's Attack vs Defender's Defense
    SPECIAL,  // Uses Attacker's Sp. Atk vs Defender's Sp. Def
    STATUS    // Does not deal direct damage (e.g., Growl, Tail Whip)
};

struct MoveData {
    std::string name;
    PokemonType type;
    MoveCategory category;
    int power;
    int accuracy;      // 1 to 100; 0 means the move never misses
    int maxPP;
    std::string animation_key;
    StatusCondition effect = StatusCondition::NONE; // status the move can inflict
    int effectChance = 0;                           // % chance (STATUS moves: 100)

    // Stat stage changes: on the user (statsSelf) or the target, with a % chance
    // (STATUS moves always apply them).
    std::vector<std::pair<BattleStat, int>> statChanges;
    bool statsSelf = false;
    int statChance = 100;
};

// "ATTACK", "SP_DEFENSE", ... Returns false for an unknown name.
bool ParseBattleStat(const std::string& name, BattleStat& out);
// "Attack", "Sp. Def", "accuracy", ... for battle messages.
std::string BattleStatName(BattleStat stat);

// Used automatically when the active Pokemon has no PP left in any move.
inline const std::string STRUGGLE_MOVE = "Struggle";

class MoveDatabase {
public:
    // Called once when the game starts to load all moves
    static void Init();
    
    // Quick lookup for move stats
    static const MoveData& GetMove(const std::string& moveName);
    
    // Safety check
    static bool HasMove(const std::string& moveName);

private:
    static std::unordered_map<std::string, MoveData> s_Moves;
};