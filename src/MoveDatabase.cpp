#include "MoveDatabase.hpp"
#include "ResourcePaths.hpp"
#include "Util/Logger.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include <unordered_map>

using json = nlohmann::json;

std::unordered_map<std::string, MoveData> MoveDatabase::s_Moves;

// --- Helper Parsers ---
static PokemonType ParseType(const std::string& typeStr) {
    static const std::unordered_map<std::string, PokemonType> typeMap = {
        {"NORMAL", PokemonType::NORMAL}, {"FIRE", PokemonType::FIRE},
        {"WATER", PokemonType::WATER}, {"GRASS", PokemonType::GRASS},
        {"ELECTRIC", PokemonType::ELECTRIC}, {"PSYCHIC", PokemonType::PSYCHIC},
        {"FIGHTING", PokemonType::FIGHTING}, {"ROCK", PokemonType::ROCK},
        {"POISON", PokemonType::POISON}, {"DARK", PokemonType::DARK},
        {"FLYING", PokemonType::FLYING}, {"GROUND", PokemonType::GROUND},
        {"DRAGON", PokemonType::DRAGON}, {"BUG", PokemonType::BUG},
        {"GHOST", PokemonType::GHOST}, {"FAIRY", PokemonType::FAIRY},
        {"ICE", PokemonType::ICE}, {"STEEL", PokemonType::STEEL}
    };
    
    auto it = typeMap.find(typeStr);
    if (it != typeMap.end()) {
        return it->second;
    }
    
    LOG_ERROR("Unknown PokemonType: {}. Defaulting to NORMAL.", typeStr);
    return PokemonType::NORMAL;
}

static StatusCondition ParseStatus(const std::string& statusStr) {
    if (statusStr.empty() || statusStr == "NONE") return StatusCondition::NONE;
    StatusCondition status = Pokemon::StatusFromString(statusStr);
    if (status == StatusCondition::NONE) {
        LOG_ERROR("Unknown status effect: {}. Ignoring it.", statusStr);
    }
    return status;
}

static MoveCategory ParseCategory(const std::string& catStr) {
    if (catStr == "PHYSICAL") return MoveCategory::PHYSICAL;
    if (catStr == "SPECIAL")  return MoveCategory::SPECIAL;
    if (catStr == "STATUS")   return MoveCategory::STATUS;
    
    LOG_ERROR("Unknown MoveCategory: {}. Defaulting to STATUS.", catStr);
    return MoveCategory::STATUS;
}

// --- Main Init ---
void MoveDatabase::Init() {
    // Open the JSON file (Adjust path to your project's directory structure)
    const std::string RES        = ResourcePaths::Root();
    const std::string MOVES = RES + "/data/moves.json";
    std::ifstream file(MOVES);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open moves.json! Moves database is empty.");
        return;
    }

    try {
        json j;
        file >> j;

        for (auto& el : j.items()) {
            const std::string& moveName = el.key();
            const auto& data = el.value();

            MoveData move;
            move.name     = moveName;
            move.type     = ParseType(data.value("type", "NORMAL"));
            move.category = ParseCategory(data.value("category", "STATUS"));
            move.power    = data.value("power", 0);
            move.accuracy = data.value("accuracy", 100);
            move.maxPP    = data.value("pp", 0);
            
            // --- NEW LINE: Extract the animation key with a safe fallback ---
            move.animation_key = data.value("animation_key", "Move:TACKLE");

            move.effect       = ParseStatus(data.value("effect", "NONE"));
            move.effectChance = data.value("effectChance", 0);

            // "stats": {"ACCURACY": -1}, "statTarget": "SELF"|"TARGET", "statChance": 10
            if (data.contains("stats")) {
                for (auto& st : data["stats"].items()) {
                    BattleStat stat;
                    if (ParseBattleStat(st.key(), stat))
                        move.statChanges.emplace_back(stat, st.value().get<int>());
                    else
                        LOG_ERROR("Move {}: unknown stat {}. Ignoring it.", moveName, st.key());
                }
                move.statsSelf  = data.value("statTarget", "TARGET") == "SELF";
                move.statChance = data.value("statChance", 100);
            }

            s_Moves[moveName] = move;
        }

        LOG_TRACE("MoveDatabase successfully loaded {} moves from JSON.", s_Moves.size());

    } catch (const json::exception& e) {
        LOG_ERROR("JSON Parsing error in moves.json: {}", e.what());
    }
}

const MoveData& MoveDatabase::GetMove(const std::string& moveName) {
    auto it = s_Moves.find(moveName);
    if (it == s_Moves.end()) {
        LOG_ERROR("Move '{}' not found!", moveName);
        static const MoveData empty = [] {
            MoveData m;
            m.name = "Unknown";
            m.type = PokemonType::NORMAL;
            m.category = MoveCategory::STATUS;
            m.power = m.accuracy = m.maxPP = 0;
            return m;
        }();
        return empty;
    }
    return it->second;
}

bool MoveDatabase::HasMove(const std::string& moveName) {
    return s_Moves.count(moveName) > 0;
}

bool ParseBattleStat(const std::string& name, BattleStat& out) {
    static const std::pair<const char*, BattleStat> names[] = {
        {"ATTACK", BattleStat::ATTACK},       {"DEFENSE", BattleStat::DEFENSE},
        {"SP_ATTACK", BattleStat::SP_ATTACK}, {"SP_DEFENSE", BattleStat::SP_DEFENSE},
        {"SPEED", BattleStat::SPEED},         {"ACCURACY", BattleStat::ACCURACY},
        {"EVASION", BattleStat::EVASION},
    };
    for (const auto& n : names) {
        if (name == n.first) {
            out = n.second;
            return true;
        }
    }
    return false;
}

std::string BattleStatName(BattleStat stat) {
    switch (stat) {
        case BattleStat::ATTACK:     return "Attack";
        case BattleStat::DEFENSE:    return "Defense";
        case BattleStat::SP_ATTACK:  return "Sp. Atk";
        case BattleStat::SP_DEFENSE: return "Sp. Def";
        case BattleStat::SPEED:      return "Speed";
        case BattleStat::ACCURACY:   return "accuracy";
        case BattleStat::EVASION:    return "evasiveness";
    }
    return "stat";
}
