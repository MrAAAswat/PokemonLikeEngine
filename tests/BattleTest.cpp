#include "ResourcePaths.hpp"
#include "BattleManager.hpp"
#include "TestHelpers.hpp"
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>

class BattleTest : public GameDataTest {
protected:
    void SetUp() override {
        GameDataTest::SetUp();
        srand(12345);
    }

    // A plain Normal-type Pokemon with fixed stats (legacy constructor).
    static std::shared_ptr<Pokemon> Dummy(const std::string& name, int speed,
                                          const std::vector<std::string>& moves) {
        auto p = std::make_shared<Pokemon>(name, 50, PokemonType::NORMAL, PokemonType::NONE,
                                           500, 50, 50, 50, 50, speed, 45);
        for (const auto& m : moves) EXPECT_TRUE(p->LearnMove(m)) << m;
        return p;
    }
};

// ---- Damage & type effectiveness ------------------------------------------

TEST_F(BattleTest, NormalMoveDoesNotAffectGhost) {
    auto player = MakePokemon("Rattata", 20, {"Tackle"});
    auto enemy  = MakePokemon("Gastly", 20, {"Spite"});      // status move, no damage
    BattleManager battle(player, enemy, true);

    const int hpBefore = enemy->GetCurrentHP();
    auto result = battle.SelectMove(0);
    EXPECT_EQ(enemy->GetCurrentHP(), hpBefore);
    // Unless Rattata missed, the immunity message is shown.
    if (result.message.find("missed") == std::string::npos) {
        EXPECT_NE(result.message.find("doesn't affect"), std::string::npos) << result.message;
    }
}

TEST_F(BattleTest, SuperEffectiveMoveDealsMoreDamage) {
    // Same attacker, same move power and category: Water Gun vs Charmander
    // (2x) must out-damage Water Gun vs Squirtle (0.5x) on average.
    auto totalDamage = [](const std::string& target) {
        int total = 0;
        for (int i = 0; i < 50; ++i) {
            auto attacker = MakePokemon("Squirtle", 20, {"Water Gun"});
            auto defender = MakePokemon(target, 20, {"Growl"});
            BattleManager battle(attacker, defender, true);
            const int before = defender->GetCurrentHP();
            battle.SelectMove(0);
            total += before - defender->GetCurrentHP();
        }
        return total;
    };
    EXPECT_GT(totalDamage("Charmander"), 2 * totalDamage("Squirtle"));
}

TEST_F(BattleTest, ExpectedDamageScoreUsesTypeAndStab) {
    auto squirtle   = MakePokemon("Squirtle", 20, {"Tackle", "Water Gun"});
    auto charmander = MakePokemon("Charmander", 20, {"Growl"});
    auto gastly     = MakePokemon("Gastly", 20, {"Spite"});

    float tackle   = BattleManager::ExpectedDamageScore(*squirtle, *charmander, "Tackle");
    float waterGun = BattleManager::ExpectedDamageScore(*squirtle, *charmander, "Water Gun");
    EXPECT_GT(tackle, 0.0f);
    EXPECT_GT(waterGun, tackle);   // 40 power x1.5 STAB x2 vs 40 power x1

    EXPECT_FLOAT_EQ(BattleManager::ExpectedDamageScore(*squirtle, *gastly, "Tackle"), 0.0f);
    EXPECT_FLOAT_EQ(BattleManager::ExpectedDamageScore(*squirtle, *charmander, "Growl"), 0.0f);
}

// ---- Enemy AI --------------------------------------------------------------

TEST_F(BattleTest, TrainerPicksHighestExpectedDamage) {
    auto player = MakePokemon("Charmander", 20, {"Scratch"});
    auto enemy  = MakePokemon("Squirtle", 20, {"Tackle", "Tail Whip", "Water Gun"});
    BattleManager battle(player, enemy, /*isWild=*/false);
    for (int i = 0; i < 100; ++i) EXPECT_EQ(battle.ChooseEnemyMove(), 2);
}

TEST_F(BattleTest, TrainerAvoidsMovesTheTargetIsImmuneTo) {
    auto player = MakePokemon("Gastly", 20, {"Lick"});
    auto enemy  = MakePokemon("Pikachu", 20, {"Quick Attack", "Thunder Shock"});
    BattleManager battle(player, enemy, false);
    for (int i = 0; i < 100; ++i) EXPECT_EQ(battle.ChooseEnemyMove(), 1);
}

TEST_F(BattleTest, TrainerSkipsMovesWithoutPP) {
    auto player = MakePokemon("Charmander", 20, {"Scratch"});
    auto enemy  = MakePokemon("Squirtle", 20, {"Tackle", "Water Gun"});
    enemy->SetMovePP(1, 0);
    BattleManager battle(player, enemy, false);
    EXPECT_EQ(battle.ChooseEnemyMove(), 0);
    enemy->SetMovePP(0, 0);
    EXPECT_EQ(battle.ChooseEnemyMove(), -1);   // Struggle
}

TEST_F(BattleTest, TrainerWithOnlyStatusMovesStillActs) {
    auto player = MakePokemon("Charmander", 20, {"Scratch"});
    auto enemy  = MakePokemon("Squirtle", 20, {"Tail Whip", "Withdraw"});
    BattleManager battle(player, enemy, false);
    std::set<int> seen;
    for (int i = 0; i < 100; ++i) seen.insert(battle.ChooseEnemyMove());
    EXPECT_EQ(seen, (std::set<int>{0, 1}));
}

TEST_F(BattleTest, WildPokemonStillChooseAtRandom) {
    auto player = MakePokemon("Charmander", 20, {"Scratch"});
    auto enemy  = MakePokemon("Squirtle", 20, {"Tackle", "Water Gun"});
    BattleManager battle(player, enemy, /*isWild=*/true);
    std::set<int> seen;
    for (int i = 0; i < 100; ++i) seen.insert(battle.ChooseEnemyMove());
    EXPECT_EQ(seen, (std::set<int>{0, 1}));
}

// ---- Turn order ------------------------------------------------------------

TEST_F(BattleTest, FasterPokemonMovesFirst) {
    auto player = Dummy("Slow", 10, {"Growl"});
    auto enemy  = Dummy("Fast", 90, {"Growl"});
    BattleManager battle(player, enemy, true);
    auto result = battle.SelectMove(0);
    EXPECT_EQ(result.message.rfind("Fast used", 0), 0u) << result.message;
}

TEST_F(BattleTest, SpeedTiesAreACoinFlip) {
    int playerFirst = 0;
    const int trials = 200;
    for (int i = 0; i < trials; ++i) {
        auto player = Dummy("Left", 50, {"Growl"});
        auto enemy  = Dummy("Right", 50, {"Growl"});
        BattleManager battle(player, enemy, true);
        auto result = battle.SelectMove(0);
        if (result.message.rfind("Left used", 0) == 0) ++playerFirst;
    }
    EXPECT_GT(playerFirst, trials / 4);
    EXPECT_LT(playerFirst, trials * 3 / 4);
}

// ---- Running away ----------------------------------------------------------

TEST_F(BattleTest, CannotRunFromTrainer) {
    auto player = Dummy("Player", 200, {"Growl"});
    auto enemy  = Dummy("Enemy", 10, {"Growl"});
    BattleManager battle(player, enemy, /*isWild=*/false);
    auto result = battle.TryEscape();
    EXPECT_EQ(battle.GetState(), BattleManager::BattleState::SELECTING_ACTION);
    EXPECT_NE(result.message.find("can't run"), std::string::npos) << result.message;
}

TEST_F(BattleTest, FasterPlayerAlwaysEscapes) {
    for (int i = 0; i < 50; ++i) {
        auto player = Dummy("Player", 100, {"Growl"});
        auto enemy  = Dummy("Enemy", 100, {"Growl"});
        BattleManager battle(player, enemy, true);
        battle.TryEscape();
        EXPECT_EQ(battle.GetState(), BattleManager::BattleState::BATTLE_ESCAPED);
    }
}

TEST_F(BattleTest, FailedEscapeCostsTheTurnAndOddsGrow) {
    int failures = 0;
    for (int i = 0; i < 50; ++i) {
        auto player = Dummy("Player", 10, {"Growl"});
        auto enemy  = Dummy("Enemy", 200, {"Growl"});   // odds start at 6+30 out of 256
        BattleManager battle(player, enemy, true);

        int attempts = 0;
        while (battle.GetState() != BattleManager::BattleState::BATTLE_ESCAPED) {
            auto result = battle.TryEscape();
            ++attempts;
            if (battle.GetState() != BattleManager::BattleState::BATTLE_ESCAPED) {
                ++failures;
                EXPECT_NE(result.message.find("Enemy used Growl"), std::string::npos)
                    << result.message;
                EXPECT_EQ(battle.GetState(), BattleManager::BattleState::SELECTING_ACTION);
            }
            ASSERT_LE(attempts, 9) << "odds exceed 255 by the 9th attempt";
        }
    }
    EXPECT_GT(failures, 0);
}

// ---- PP / Struggle ---------------------------------------------------------

TEST_F(BattleTest, StruggleWhenOutOfPP) {
    auto player = MakePokemon("Charmander", 20, {"Scratch"});
    auto enemy  = MakePokemon("Squirtle", 20, {"Tail Whip"});
    player->SetMovePP(0, 0);
    BattleManager battle(player, enemy, true);
    auto result = battle.SelectMove(0);
    EXPECT_NE(result.message.find("used Struggle"), std::string::npos) << result.message;
}

// ---- Soak test -------------------------------------------------------------

TEST_F(BattleTest, RandomBattlesEndWithoutBreakingInvariants) {
    std::ifstream f(ResourcePaths::Root() + "/data/pokemon.json");
    ASSERT_TRUE(f.is_open());
    nlohmann::json data = nlohmann::json::parse(f);
    std::vector<std::string> species;
    for (const auto& sp : data["species"]) species.push_back(sp["name"].get<std::string>());
    ASSERT_FALSE(species.empty());

    int finished = 0;
    const int battles = 2000;
    for (int b = 0; b < battles; ++b) {
        auto player = PokemonDatabase::CreatePokemon(species[rand() % species.size()], 1 + rand() % 60);
        auto enemy  = PokemonDatabase::CreatePokemon(species[rand() % species.size()], 1 + rand() % 60);
        ASSERT_NE(player, nullptr);
        ASSERT_NE(enemy, nullptr);
        BattleManager battle(player, enemy, /*isWild=*/b % 2 == 0);

        // Some pairs only know moves that deal no damage (Splash vs Transform);
        // in the game the player can run, so cap the turns instead.
        for (int turn = 0; turn < 300 && !battle.IsFinished(); ++turn) {
            const int moves = static_cast<int>(player->GetMoves().size());
            battle.SelectMove(moves > 0 ? rand() % moves : 0);
            for (const auto& p : {player, enemy}) {
                ASSERT_GE(p->GetCurrentHP(), 0);
                ASSERT_LE(p->GetCurrentHP(), p->GetMaxHP());
                for (int i = 0; i < static_cast<int>(p->GetMoves().size()); ++i)
                    ASSERT_GE(p->GetMovePP(i), 0);
            }
        }
        if (battle.IsFinished()) {
            ++finished;
            EXPECT_TRUE(player->IsFainted() || enemy->IsFainted());
        }
    }
    // Nearly every battle should end; a stuck state machine would show up here.
    EXPECT_GT(finished, battles * 95 / 100);
}

// ---- Switching after a faint ----------------------------------------------

TEST_F(BattleTest, SendingOutNextPokemonAfterFaintResumesBattle) {
    auto first  = MakePokemon("Charmander", 5, {"Scratch"});
    auto second = MakePokemon("Squirtle", 20, {"Tackle"});
    auto enemy  = MakePokemon("Geodude", 30, {"Tackle"});
    first->SetCurrentHP(1);

    BattleManager battle(first, enemy, /*isWild=*/false);
    // Charmander (1 HP) faints as soon as Geodude's Tackle hits.
    for (int i = 0; i < 20 && !first->IsFainted(); ++i) battle.SelectMove(0);
    ASSERT_TRUE(first->IsFainted());
    ASSERT_EQ(battle.GetState(), BattleManager::BattleState::BATTLE_LOST);

    battle.SetPlayerPokemon(second);
    EXPECT_EQ(battle.GetState(), BattleManager::BattleState::SELECTING_ACTION);

    // The new Pokemon can act.
    auto result = battle.SelectMove(0);
    EXPECT_NE(result.message.find("Squirtle used Tackle"), std::string::npos) << result.message;
}

TEST_F(BattleTest, SwitchingToAFaintedPokemonDoesNotResumeBattle) {
    auto first = MakePokemon("Charmander", 5, {"Scratch"});
    auto other = MakePokemon("Squirtle", 5, {"Tackle"});
    auto enemy = MakePokemon("Geodude", 30, {"Tackle"});
    first->SetCurrentHP(1);
    other->SetCurrentHP(0);

    BattleManager battle(first, enemy, false);
    for (int i = 0; i < 20 && !first->IsFainted(); ++i) battle.SelectMove(0);
    ASSERT_EQ(battle.GetState(), BattleManager::BattleState::BATTLE_LOST);
    battle.SetPlayerPokemon(other);
    EXPECT_EQ(battle.GetState(), BattleManager::BattleState::BATTLE_LOST);
}
