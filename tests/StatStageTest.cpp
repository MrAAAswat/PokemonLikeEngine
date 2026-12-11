#include "BattleManager.hpp"
#include "TestHelpers.hpp"
#include <cstdlib>

class StatStageTest : public GameDataTest {
protected:
    void SetUp() override {
        GameDataTest::SetUp();
        srand(777);
    }

    // A plain Normal-type Pokemon with the given speed and moves (lots of HP).
    static std::shared_ptr<Pokemon> Dummy(const std::string& name, int speed,
                                          const std::vector<std::string>& moves) {
        auto p = std::make_shared<Pokemon>(name, 50, PokemonType::NORMAL, PokemonType::NONE,
                                           500, 50, 50, 50, 50, speed, 45);
        for (const auto& m : moves) EXPECT_TRUE(p->LearnMove(m)) << m;
        return p;
    }
};

TEST_F(StatStageTest, MultipliersFollowTheMainGames) {
    EXPECT_FLOAT_EQ(BattleManager::StatStageMultiplier(0), 1.0f);
    EXPECT_FLOAT_EQ(BattleManager::StatStageMultiplier(2), 2.0f);
    EXPECT_FLOAT_EQ(BattleManager::StatStageMultiplier(6), 4.0f);
    EXPECT_FLOAT_EQ(BattleManager::StatStageMultiplier(-1), 2.0f / 3.0f);
    EXPECT_FLOAT_EQ(BattleManager::StatStageMultiplier(-6), 0.25f);
    EXPECT_FLOAT_EQ(BattleManager::AccuracyStageMultiplier(-1), 0.75f);
    EXPECT_FLOAT_EQ(BattleManager::AccuracyStageMultiplier(-6), 1.0f / 3.0f);
    EXPECT_FLOAT_EQ(BattleManager::AccuracyStageMultiplier(6), 3.0f);
}

TEST_F(StatStageTest, StagesStopAtPlusMinusSix) {
    auto p = Dummy("A", 50, {"Tackle"});
    EXPECT_EQ(p->ChangeStatStage(BattleStat::ATTACK, 2), 2);
    EXPECT_EQ(p->ChangeStatStage(BattleStat::ATTACK, 6), 4);
    EXPECT_EQ(p->ChangeStatStage(BattleStat::ATTACK, 1), 0);
    EXPECT_EQ(p->GetStatStage(BattleStat::ATTACK), 6);
    EXPECT_EQ(p->ChangeStatStage(BattleStat::EVASION, -7), -6);
    p->ResetStatStages();
    EXPECT_EQ(p->GetStatStage(BattleStat::ATTACK), 0);
    EXPECT_EQ(p->GetStatStage(BattleStat::EVASION), 0);
}

TEST_F(StatStageTest, SmokescreenLowersAccuracyUntilMinusSix) {
    // The player is faster, so Smokescreen comes first each turn; the enemy only
    // uses Splash, which does nothing.
    auto player = Dummy("Smoky", 90, {"Smokescreen"});
    auto enemy  = Dummy("Target", 10, {"Splash"});
    BattleManager battle(player, enemy, true);

    int fellMessages = 0;
    for (int turn = 0; turn < 8; ++turn) {
        auto text = battle.SelectMove(0).Text();
        if (text.find("Target's accuracy fell!") != std::string::npos) ++fellMessages;
        if (turn >= 6) {
            EXPECT_NE(text.find("Target's accuracy won't go any lower!"), std::string::npos) << text;
        }
    }
    // 100% accuracy and no evasion change, so every Smokescreen lands.
    EXPECT_EQ(fellMessages, 6);
    EXPECT_EQ(enemy->GetStatStage(BattleStat::ACCURACY), -6);
}

TEST_F(StatStageTest, LowAccuracyMakesMovesMiss) {
    // At -6 accuracy a 100% move hits a third of the time.
    int hits = 0;
    const int trials = 600;
    for (int i = 0; i < trials; ++i) {
        auto player = Dummy("Wall", 10, {"Splash"});
        auto enemy  = Dummy("Blind", 90, {"Tackle"});
        BattleManager battle(player, enemy, true);
        enemy->ChangeStatStage(BattleStat::ACCURACY, -6);
        if (battle.SelectMove(0).Text().find("attack missed") == std::string::npos) ++hits;
    }
    EXPECT_GT(hits, trials / 4);
    EXPECT_LT(hits, trials * 5 / 12);
}

TEST_F(StatStageTest, SwordsDanceDoublesExpectedDamage) {
    auto attacker = Dummy("A", 50, {"Tackle", "Swords Dance"});
    auto defender = Dummy("D", 50, {"Tackle"});
    const float before = BattleManager::ExpectedDamageScore(*attacker, *defender, "Tackle");

    BattleManager battle(attacker, defender, true);
    auto text = battle.SelectMove(1).Text();
    EXPECT_NE(text.find("A's Attack rose sharply!"), std::string::npos) << text;
    EXPECT_EQ(attacker->GetStatStage(BattleStat::ATTACK), 2);
    EXPECT_FLOAT_EQ(BattleManager::ExpectedDamageScore(*attacker, *defender, "Tackle"), 2 * before);
}

TEST_F(StatStageTest, AgilityLetsASlowerPokemonMoveFirst) {
    auto player = Dummy("Slow", 40, {"Agility"});
    auto enemy  = Dummy("Fast", 60, {"Splash"});
    BattleManager battle(player, enemy, true);
    EXPECT_EQ(battle.SelectMove(0).Text().rfind("Fast used", 0), 0u);
    // Speed 40 at +2 is 80, faster than 60.
    EXPECT_EQ(battle.SelectMove(0).Text().rfind("Slow used", 0), 0u);
}

TEST_F(StatStageTest, StagesResetForEachBattleAndOnSwitch) {
    auto player = Dummy("P", 50, {"Swords Dance"});
    auto bench  = Dummy("B", 50, {"Tackle"});
    auto enemy  = Dummy("E", 50, {"Splash"});
    bench->ChangeStatStage(BattleStat::DEFENSE, 3);   // left over from an earlier battle
    {
        BattleManager battle(player, enemy, true);
        battle.SelectMove(0);
        EXPECT_EQ(player->GetStatStage(BattleStat::ATTACK), 2);
        battle.SetPlayerPokemon(bench);
        EXPECT_EQ(bench->GetStatStage(BattleStat::DEFENSE), 0);
    }
    BattleManager next(player, enemy, true);
    EXPECT_EQ(player->GetStatStage(BattleStat::ATTACK), 0);
}

TEST_F(StatStageTest, UnimplementedStatusMoveSaysNothingHappened) {
    auto player = Dummy("P", 90, {"Teleport"});
    auto enemy  = Dummy("E", 10, {"Splash"});
    BattleManager battle(player, enemy, true);
    auto text = battle.SelectMove(0).Text();
    EXPECT_NE(text.find("P used Teleport!\nBut nothing happened!"), std::string::npos) << text;
}

TEST_F(StatStageTest, MovesJsonStatsAreLoaded) {
    const MoveData smoke = MoveDatabase::GetMove("Smokescreen");
    ASSERT_EQ(smoke.statChanges.size(), 1u);
    EXPECT_EQ(smoke.statChanges[0].first, BattleStat::ACCURACY);
    EXPECT_EQ(smoke.statChanges[0].second, -1);
    EXPECT_FALSE(smoke.statsSelf);

    const MoveData psychic = MoveDatabase::GetMove("Psychic");
    EXPECT_EQ(psychic.statChance, 10);
    EXPECT_TRUE(MoveDatabase::GetMove("Close Combat").statsSelf);
}
