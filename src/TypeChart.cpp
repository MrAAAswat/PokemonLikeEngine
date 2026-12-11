#include "TypeChart.hpp"
#include "ResourcePaths.hpp"
#include "Util/Logger.hpp"
#include <fstream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

std::unordered_map<PokemonType, std::unordered_map<PokemonType, float>> TypeChart::s_Chart;

bool TypeChart::ParseType(const std::string& name, PokemonType& out) {
    static const std::unordered_map<std::string, PokemonType> types = {
        {"NORMAL", PokemonType::NORMAL},     {"FIRE", PokemonType::FIRE},
        {"WATER", PokemonType::WATER},       {"GRASS", PokemonType::GRASS},
        {"ELECTRIC", PokemonType::ELECTRIC}, {"ICE", PokemonType::ICE},
        {"FIGHTING", PokemonType::FIGHTING}, {"POISON", PokemonType::POISON},
        {"GROUND", PokemonType::GROUND},     {"FLYING", PokemonType::FLYING},
        {"PSYCHIC", PokemonType::PSYCHIC},   {"BUG", PokemonType::BUG},
        {"ROCK", PokemonType::ROCK},         {"GHOST", PokemonType::GHOST},
        {"DRAGON", PokemonType::DRAGON},     {"DARK", PokemonType::DARK},
        {"STEEL", PokemonType::STEEL},       {"FAIRY", PokemonType::FAIRY},
    };
    auto it = types.find(name);
    if (it == types.end()) return false;
    out = it->second;
    return true;
}

void TypeChart::Init() {
    LoadFromFile(ResourcePaths::Root() + "/data/types.json");
}

bool TypeChart::LoadFromFile(const std::string& path) {
    s_Chart.clear();

    std::ifstream file(path);
    if (!file.is_open()) {
        LOG_ERROR("Failed to open {}: every type matchup will be 1x.", path);
        return false;
    }

    try {
        json j;
        file >> j;
        for (const auto& [attackName, row] : j.items()) {
            if (!attackName.empty() && attackName[0] == '_') continue;  // comments
            PokemonType attack;
            if (!ParseType(attackName, attack)) {
                LOG_ERROR("types.json: unknown attacking type '{}'", attackName);
                continue;
            }
            for (const auto& [defendName, value] : row.items()) {
                PokemonType defend;
                if (!ParseType(defendName, defend)) {
                    LOG_ERROR("types.json: unknown defending type '{}' in {}", defendName, attackName);
                    continue;
                }
                s_Chart[attack][defend] = value.get<float>();
            }
        }
    } catch (const json::exception& e) {
        LOG_ERROR("Failed to parse {}: {}. Every type matchup will be 1x.", path, e.what());
        s_Chart.clear();
        return false;
    }
    return true;
}

float TypeChart::GetEffectiveness(PokemonType attack, PokemonType defend) {
    auto row = s_Chart.find(attack);
    if (row == s_Chart.end()) return 1.0f;
    auto cell = row->second.find(defend);
    return cell == row->second.end() ? 1.0f : cell->second;
}

float TypeChart::GetEffectiveness(PokemonType attack, const Pokemon& defender) {
    float e = GetEffectiveness(attack, defender.GetType1());
    if (defender.GetType2() != PokemonType::NONE && defender.GetType2() != defender.GetType1())
        e *= GetEffectiveness(attack, defender.GetType2());
    return e;
}
