#include "BattleManager.hpp"
#include "TestHelpers.hpp"
#include <cstdlib>

using Type = BattleEvent::Type;

class BattleEventTest : public GameDataTest {
protected:
    void SetUp() override {
        GameDataTest::SetUp();
        srand(4242);
    }

    // Readable dump for failure messages.
    static std::string Dump(const BattleEvents& events) {
        std::string out;
        for (const auto& e : events) out += "  " + e.ToString() + "\n";
        return out;
    }

    static int IndexOf(const BattleEvents& events, Type type, int from = 0) {
        for (int i = from; i < static_cast<int>(events.size()); ++i)
            if (events[i].type == type) return i;
        return -1;
    }
};

TEST_F(BattleEventTest, AHitIsTextThenAnimationThenHpChange) {
    // Pidgey's only move is Tackle (100% accuracy); Squirtle only uses Tail Whip,
    // which does no damage, so the one HP change in the turn is Pidgey's hit.
    auto player = MakePokemon("Squirtle", 10, {"Tail Whip"});
    auto enemy  = MakePokemon("Pidgey", 10, {"Tackle"});
    BattleManager battle(player, enemy, true);
    auto result = battle.SelectMove(0);
    const auto& ev = result.events;

    int used = -1;
    for (int i = 0; i < static_cast<int>(ev.size()); ++i)
        if (ev[i].IsMessage() && ev[i].text == "Pidgey used Tackle!") used = i;
    ASSERT_GE(used, 0) << Dump(ev);

    ASSERT_LT(used + 2, static_cast<int>(ev.size())) << Dump(ev);
    EXPECT_EQ(ev[used + 1].type, Type::PlayAnimation) << Dump(ev);
    EXPECT_EQ(ev[used + 1].text, MoveDatabase::GetMove("Tackle").animation_key);
    EXPECT_TRUE(ev[used + 1].playerSide) << "Pidgey's Tackle is aimed at the player";

    EXPECT_EQ(ev[used + 2].type, Type::HpChanged) << Dump(ev);
    EXPECT_TRUE(ev[used + 2].playerSide);
    EXPECT_EQ(ev[used + 2].value, player->GetCurrentHP());
}

TEST_F(BattleEventTest, FaintIsHpZeroThenFaintedThenExp) {
    auto player = MakePokemon("Charmander", 30, {"Scratch"});
    auto enemy  = MakePokemon("Rattata", 2, {"Tail Whip"});
    enemy->SetCurrentHP(1);
    BattleManager battle(player, enemy, true);

    BattleManager::TurnResult result;
    for (int i = 0; i < 10 && !enemy->IsFainted(); ++i) result = battle.SelectMove(0);
    ASSERT_TRUE(enemy->IsFainted());
    const auto& ev = result.events;

    int hp = -1;
    for (int i = 0; i < static_cast<int>(ev.size()); ++i)
        if (ev[i].type == Type::HpChanged && !ev[i].playerSide && ev[i].value == 0) hp = i;
    ASSERT_GE(hp, 0) << Dump(ev);
    int fainted = -1, exp = -1;
    for (int i = hp; i < static_cast<int>(ev.size()); ++i) {
        if (ev[i].IsMessage() && ev[i].text == "Rattata fainted!") fainted = i;
        if (ev[i].IsMessage() && ev[i].text.find("gained") != std::string::npos) exp = i;
    }
    EXPECT_GT(fainted, hp) << Dump(ev);
    EXPECT_GT(exp, fainted) << Dump(ev);
    EXPECT_TRUE(result.enemyFainted);
    EXPECT_EQ(battle.GetState(), BattleManager::BattleState::BATTLE_WON);
}

TEST_F(BattleEventTest, LevelUpEventsCarryLevelAndNewMoves) {
    auto p = MakePokemon("Charmander", 6, {"Scratch", "Growl"});
    auto levels = p->GainExp(Pokemon::ExpToNextLevel(6));
    ASSERT_EQ(levels, std::vector<int>{7});
    auto ev = BattleManager::LevelUpEvents(*p, levels);

    ASSERT_GE(ev.size(), 3u) << Dump(ev);
    EXPECT_EQ(ev[0].type, Type::LevelUp);
    EXPECT_EQ(ev[1].text, "Charmander grew to Lv. 7!");
    EXPECT_EQ(ev[2].text, "Charmander learned Ember!");
    EXPECT_TRUE(p->KnowsMove("Ember"));
}

TEST_F(BattleEventTest, FullMovesetAsksToForgetWithPartyIndex) {
    auto p = MakePokemon("Charmander", 6, {"Scratch", "Growl", "Tackle", "Leer"});
    auto levels = p->GainExp(Pokemon::ExpToNextLevel(6));
    auto ev = BattleManager::LevelUpEvents(*p, levels, /*partyIndex=*/2);

    int learn = IndexOf(ev, Type::LearnMove);
    ASSERT_GE(learn, 0) << Dump(ev);
    EXPECT_EQ(ev[learn].text, "Ember");
    EXPECT_EQ(ev[learn].value, 2);
    EXPECT_FALSE(p->KnowsMove("Ember"));   // the UI decides what to forget
}

TEST_F(BattleEventTest, NoTextLooksLikeAnOldTag) {
    // Every non-text step is a typed event now: no message line may carry a
    // "[...]" tag or several lines.
    std::vector<std::string> species = {"Pikachu", "Gastly", "Geodude", "Charmander",
                                        "Squirtle", "Bulbasaur", "Zubat", "Rattata"};
    for (int b = 0; b < 200; ++b) {
        auto player = PokemonDatabase::CreatePokemon(species[rand() % species.size()], 5 + rand() % 30);
        auto enemy  = PokemonDatabase::CreatePokemon(species[rand() % species.size()], 5 + rand() % 30);
        BattleManager battle(player, enemy, b % 2 == 0);
        for (int turn = 0; turn < 50 && !battle.IsFinished(); ++turn) {
            const int n = static_cast<int>(player->GetMoves().size());
            auto result = battle.SelectMove(n > 0 ? rand() % n : 0);
            for (const auto& e : result.events) {
                if (!e.IsMessage()) continue;
                ASSERT_FALSE(e.text.empty());
                ASSERT_NE(e.text[0], '[') << e.text;
                ASSERT_EQ(e.text.find('\n'), std::string::npos) << e.text;
            }
        }
    }
}

TEST(BattleEventBasics, MessagesTextSkipsNonText) {
    BattleEvents ev = {BattleEvent::Message("A"), BattleEvent::Hp(true, 3),
                       BattleEvent::Animation("Move:TACKLE", false), BattleEvent::Message("B")};
    EXPECT_EQ(MessagesText(ev), "A\nB");
    EXPECT_EQ(ev[1].ToString(), "[HP player 3]");
    EXPECT_EQ(ev[2].ToString(), "[ANIM Move:TACKLE -> enemy]");
}
