#pragma once
#include "Pokemon.hpp"
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>

struct PokemonSpeciesData {
    int id;
    std::string name;
    PokemonType type1;
    PokemonType type2;
    int baseHP, baseAttack, baseDefense;
    int baseSpAtk, baseSpDef, baseSpeed;
    int catchRate;
    int baseExp;
    std::vector<std::pair<int, std::string>> levelUpMoves; // (level, move name)
    std::string evolvesTo;   // empty if this species does not evolve by level
    int evolveLevel = 0;

    BaseStats GetBaseStats() const {
        return { baseHP, baseAttack, baseDefense, baseSpAtk, baseSpDef, baseSpeed };
    }
};

class PokemonDatabase {
public:
    static void Init();
    static std::shared_ptr<Pokemon> CreatePokemon(const std::string& speciesName, int level);
    static const PokemonSpeciesData* GetSpecies(const std::string& name);

    // Moves the species learns at exactly `level` that exist in moves.json.
    static std::vector<std::string> GetMovesLearnedAt(const std::string& speciesName, int level);

    // Species this Pokemon would evolve into now, or nullptr.
    static const PokemonSpeciesData* GetEvolution(const Pokemon& pokemon);

    // Turns the Pokemon into its evolution. Returns false if it can't evolve.
    static bool Evolve(Pokemon& pokemon);

    // EXP for defeating `defeated` (main-series formula, x1.5 against trainers).
    static int ExpYield(const Pokemon& defeated, bool trainerBattle);

private:
    static std::unordered_map<std::string, PokemonSpeciesData> s_Species;
};