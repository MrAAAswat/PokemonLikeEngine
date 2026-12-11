#include "TestHelpers.hpp"

class PokemonTest : public GameDataTest {};

TEST_F(PokemonTest, StatFormula) {
    // HP = 2*Base*L/100 + L + 10; others = 2*Base*L/100 + 5 (no IVs/EVs).
    auto p = PokemonDatabase::CreatePokemon("Bulbasaur", 50);  // 45/49/49/65/65/45
    ASSERT_NE(p, nullptr);
    EXPECT_EQ(p->GetMaxHP(), 45 + 50 + 10);
    EXPECT_EQ(p->GetAttack(), 49 + 5);
    EXPECT_EQ(p->GetDefense(), 49 + 5);
    EXPECT_EQ(p->GetSpecialAttack(), 65 + 5);
    EXPECT_EQ(p->GetSpecialDefense(), 65 + 5);
    EXPECT_EQ(p->GetSpeed(), 45 + 5);
}

TEST_F(PokemonTest, ExpCurveIsMediumFast) {
    // Total EXP for level L is L^3, so each step is (L+1)^3 - L^3.
    EXPECT_EQ(Pokemon::ExpToNextLevel(1), 7);
    EXPECT_EQ(Pokemon::ExpToNextLevel(10), 11 * 11 * 11 - 10 * 10 * 10);
}

TEST_F(PokemonTest, GainExpLevelsUpAndFlagsEvolution) {
    auto p = PokemonDatabase::CreatePokemon("Charmander", 15);
    ASSERT_NE(p, nullptr);
    auto levels = p->GainExp(Pokemon::ExpToNextLevel(15));
    ASSERT_EQ(levels, std::vector<int>{16});
    EXPECT_TRUE(p->CanEvolve());
    ASSERT_TRUE(PokemonDatabase::Evolve(*p));
    EXPECT_EQ(p->GetName(), "Charmeleon");
}

TEST_F(PokemonTest, NewEvolutionsAreUsable) {
    auto p = PokemonDatabase::CreatePokemon("Magikarp", 20);
    ASSERT_NE(p, nullptr);
    ASSERT_TRUE(PokemonDatabase::Evolve(*p));
    EXPECT_EQ(p->GetName(), "Gyarados");
}

TEST_F(PokemonTest, FormerStruggleOnlySpeciesKnowAMove) {
    // These species had no move in moves.json at low level and could only Struggle.
    for (const char* name : {"Zubat", "Golbat", "Farfetch'd", "Hitmonlee", "Pinsir",
                             "Magikarp", "Ditto", "Mew"}) {
        auto p = PokemonDatabase::CreatePokemon(name, 5);
        ASSERT_NE(p, nullptr) << name;
        EXPECT_FALSE(p->GetMoves().empty()) << name;
    }
}

TEST_F(PokemonTest, PPIsUsedAndRestored) {
    auto p = MakePokemon("Pikachu", 10, {"Thunder Shock"});
    const int max = p->GetMoveMaxPP(0);
    EXPECT_TRUE(p->UseMovePP(0));
    EXPECT_EQ(p->GetMovePP(0), max - 1);
    p->SetMovePP(0, 0);
    EXPECT_FALSE(p->HasUsableMove());
    EXPECT_FALSE(p->UseMovePP(0));
    p->RestorePP();
    EXPECT_EQ(p->GetMovePP(0), max);
}
