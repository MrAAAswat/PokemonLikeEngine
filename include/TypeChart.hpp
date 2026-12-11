#pragma once
#include "Pokemon.hpp"
#include <string>
#include <unordered_map>

// Type effectiveness, loaded from Resources/data/types.json.
class TypeChart {
public:
    // Loads the chart. Call once at start, like the other databases.
    static void Init();
    // Loads from another file (tests). Returns false if it could not be read.
    static bool LoadFromFile(const std::string& path);

    // Multiplier for one attacking type against one defending type:
    // 0, 0.5, 1 or 2. Pairs not in the file, and NONE on either side, are 1.
    static float GetEffectiveness(PokemonType attack, PokemonType defend);
    // Against a Pokemon with one or two types (product of both).
    static float GetEffectiveness(PokemonType attack, const Pokemon& defender);

    // "FIRE" -> PokemonType::FIRE. Returns false for an unknown name.
    static bool ParseType(const std::string& name, PokemonType& out);

private:
    static std::unordered_map<PokemonType, std::unordered_map<PokemonType, float>> s_Chart;
};
