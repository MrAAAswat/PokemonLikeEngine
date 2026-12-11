#include "TestHelpers.hpp"

using T = PokemonType;

class TypeChartTest : public GameDataTest {};

TEST_F(TypeChartTest, NormalRowExists) {
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::NORMAL, T::GHOST), 0.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::NORMAL, T::ROCK), 0.5f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::NORMAL, T::STEEL), 0.5f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::NORMAL, T::NORMAL), 1.0f);
}

TEST_F(TypeChartTest, PsychicAndGhostUseCurrentChart) {
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::PSYCHIC, T::GHOST), 1.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::GHOST, T::PSYCHIC), 2.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::PSYCHIC, T::DARK), 0.0f);
}

TEST_F(TypeChartTest, DarkSteelFairyHaveMatchups) {
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::DARK, T::PSYCHIC), 2.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::DARK, T::FAIRY), 0.5f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::STEEL, T::FAIRY), 2.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::POISON, T::STEEL), 0.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::DRAGON, T::FAIRY), 0.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::FAIRY, T::DRAGON), 2.0f);
}

TEST_F(TypeChartTest, ImmunitiesKeptFromOldTable) {
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::ELECTRIC, T::GROUND), 0.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::GROUND, T::FLYING), 0.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::FIGHTING, T::GHOST), 0.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::GHOST, T::NORMAL), 0.0f);
}

TEST_F(TypeChartTest, NoneIsNeutral) {
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::FIRE, T::NONE), 1.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::NONE, T::FIRE), 1.0f);
}

TEST_F(TypeChartTest, DualTypesMultiply) {
    auto gyarados = PokemonDatabase::CreatePokemon("Gyarados", 30);   // Water/Flying
    ASSERT_NE(gyarados, nullptr);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::ELECTRIC, *gyarados), 4.0f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::GROUND, *gyarados), 0.0f);

    auto bulbasaur = PokemonDatabase::CreatePokemon("Bulbasaur", 5);  // Grass/Poison
    ASSERT_NE(bulbasaur, nullptr);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::WATER, *bulbasaur), 0.5f);
    EXPECT_FLOAT_EQ(TypeChart::GetEffectiveness(T::PSYCHIC, *bulbasaur), 2.0f);
}

TEST_F(TypeChartTest, ParseTypeKnowsAll18) {
    const char* names[] = {"NORMAL", "FIRE", "WATER", "GRASS", "ELECTRIC", "ICE",
                           "FIGHTING", "POISON", "GROUND", "FLYING", "PSYCHIC", "BUG",
                           "ROCK", "GHOST", "DRAGON", "DARK", "STEEL", "FAIRY"};
    for (const char* n : names) {
        PokemonType t = T::NONE;
        EXPECT_TRUE(TypeChart::ParseType(n, t)) << n;
        EXPECT_NE(t, T::NONE) << n;
    }
    PokemonType t;
    EXPECT_FALSE(TypeChart::ParseType("SOUND", t));
}
