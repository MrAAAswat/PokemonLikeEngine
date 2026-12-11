#include "PokemonDatabase.hpp"
#include "ResourcePaths.hpp"
#include "MoveDatabase.hpp"
#include "Util/Logger.hpp"
#include <fstream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

std::unordered_map<std::string, PokemonSpeciesData> PokemonDatabase::s_Species;

// Helper to convert string -> PokemonType
static PokemonType StringToType(const std::string& s) {
    static const std::unordered_map<std::string, PokemonType> map = {
        {"NONE", PokemonType::NONE},
        {"NORMAL", PokemonType::NORMAL},
        {"FIRE", PokemonType::FIRE},
        {"WATER", PokemonType::WATER},
        {"GRASS", PokemonType::GRASS},
        {"ELECTRIC", PokemonType::ELECTRIC},
        {"ICE", PokemonType::ICE},
        {"FIGHTING", PokemonType::FIGHTING},
        {"POISON", PokemonType::POISON},
        {"GROUND", PokemonType::GROUND},
        {"FLYING", PokemonType::FLYING},
        {"PSYCHIC", PokemonType::PSYCHIC},
        {"BUG", PokemonType::BUG},
        {"ROCK", PokemonType::ROCK},
        {"GHOST", PokemonType::GHOST},
        {"DRAGON", PokemonType::DRAGON},
        {"DARK", PokemonType::DARK},
        {"STEEL", PokemonType::STEEL},
        {"FAIRY", PokemonType::FAIRY}
    };
    auto it = map.find(s);
    return (it != map.end()) ? it->second : PokemonType::NONE;
}

void PokemonDatabase::Init() {
    std::string path = ResourcePaths::Root() + "/data/pokemon.json";
    std::ifstream file(path);
    if (!file.is_open()) {
        LOG_ERROR("Cannot open {}", path);
        return;
    }

    json data;
    file >> data;

    for (const auto& sp : data["species"]) {
        PokemonSpeciesData species;
        species.id          = sp["id"];
        species.name        = sp["name"];
        species.type1       = StringToType(sp["type1"]);
        species.type2       = StringToType(sp.value("type2", "NONE"));
        species.baseHP      = sp["baseHP"];
        species.baseAttack  = sp["baseAttack"];
        species.baseDefense = sp["baseDefense"];
        species.baseSpAtk   = sp["baseSpAtk"];
        species.baseSpDef   = sp["baseSpDef"];
        species.baseSpeed   = sp["baseSpeed"];
        species.catchRate   = sp.value("catchRate", 45);
        species.baseExp     = sp.value("baseExp", 64);
        species.evolvesTo   = sp.value("evolvesTo", "");
        species.evolveLevel = sp.value("evolveLevel", 0);

        // Learnset
        if (sp.contains("moves")) {
            for (const auto& moveEntry : sp["moves"]) {
                species.levelUpMoves.emplace_back(
                    moveEntry["level"].get<int>(),
                    moveEntry["move"].get<std::string>()
                );
            }
        }

        s_Species[species.name] = species;
    }

    LOG_INFO("Loaded {} Pokémon species from JSON.", s_Species.size());
}

std::shared_ptr<Pokemon> PokemonDatabase::CreatePokemon(const std::string& speciesName, int level) {
    auto it = s_Species.find(speciesName);
    if (it == s_Species.end()) {
        LOG_ERROR("Pokemon species not found: {}", speciesName);
        return nullptr;
    }

    const auto& data = it->second;
    level = std::clamp(level, 1, Pokemon::MAX_LEVEL);

    auto pkmn = std::make_shared<Pokemon>(
        data.name, level, data.type1, data.type2,
        data.baseHP, data.baseAttack, data.baseDefense,
        data.baseSpAtk, data.baseSpDef, data.baseSpeed,
        data.catchRate
    );
    pkmn->SetBaseStats(data.GetBaseStats());   // scales stats to the level

    // Like the main series, a Pokemon knows the last 4 moves it could have
    // learned by now. Moves missing from moves.json are skipped.
    std::vector<std::string> known;
    for (const auto& [learnLevel, moveName] : data.levelUpMoves) {
        if (learnLevel > level) continue;
        if (!MoveDatabase::HasMove(moveName)) {
            LOG_WARN("{} learns '{}', which is not in moves.json. Skipped.", data.name, moveName);
            continue;
        }
        known.erase(std::remove(known.begin(), known.end(), moveName), known.end());
        known.push_back(moveName);
    }
    size_t first = known.size() > Pokemon::MAX_MOVES ? known.size() - Pokemon::MAX_MOVES : 0;
    for (size_t i = first; i < known.size(); ++i) {
        pkmn->LearnMove(known[i]);
    }

    return pkmn;
}

std::vector<std::string> PokemonDatabase::GetMovesLearnedAt(const std::string& speciesName, int level) {
    std::vector<std::string> result;
    const PokemonSpeciesData* data = GetSpecies(speciesName);
    if (!data) return result;
    for (const auto& [learnLevel, moveName] : data->levelUpMoves) {
        if (learnLevel == level && MoveDatabase::HasMove(moveName)) {
            result.push_back(moveName);
        }
    }
    return result;
}

const PokemonSpeciesData* PokemonDatabase::GetEvolution(const Pokemon& pokemon) {
    const PokemonSpeciesData* data = GetSpecies(pokemon.GetName());
    if (!data || data->evolvesTo.empty() || data->evolveLevel <= 0) return nullptr;
    if (pokemon.GetLevel() < data->evolveLevel) return nullptr;
    return GetSpecies(data->evolvesTo);
}

bool PokemonDatabase::Evolve(Pokemon& pokemon) {
    const PokemonSpeciesData* target = GetEvolution(pokemon);
    if (!target) return false;
    pokemon.SetSpecies(target->name, target->type1, target->type2,
                       target->GetBaseStats(), target->catchRate);
    return true;
}

int PokemonDatabase::ExpYield(const Pokemon& defeated, bool trainerBattle) {
    const PokemonSpeciesData* data = GetSpecies(defeated.GetName());
    int baseExp = data ? data->baseExp : 64;
    int exp = std::max(1, baseExp * defeated.GetLevel() / 7);
    if (trainerBattle) exp = exp * 3 / 2;
    return exp;
}

const PokemonSpeciesData* PokemonDatabase::GetSpecies(const std::string& name) {
    auto it = s_Species.find(name);
    return (it != s_Species.end()) ? &it->second : nullptr;
}