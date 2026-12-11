#pragma once
#include <string>
#include <vector>

// One step of battle output. BattleManager produces them in order; BattleUI
// plays them back one at a time (text waits for Z, the rest animate).
struct BattleEvent {
    enum class Type {
        Message,        // show `text` (one line) and wait for Z
        PlayAnimation,  // play the move animation `text` aimed at the player (`playerSide`) or enemy
        HpChanged,      // animate the HP bar of the player (`playerSide`) or enemy to `value`
        LevelUp,        // the active Pokemon gained a level: refresh its panel and HP bar
        RefreshPlayer,  // the active Pokemon changed (evolved): reload its sprite and panel
        LearnMove,      // `text` wants a 5th move; `value` = party index, or -1 for the active one
    };

    Type type = Type::Message;
    std::string text;
    bool playerSide = false;
    int value = 0;

    static BattleEvent Message(std::string line);
    static BattleEvent Animation(std::string animationKey, bool targetIsPlayer);
    static BattleEvent Hp(bool playerSide, int hp);
    static BattleEvent LevelUp();
    static BattleEvent RefreshPlayer();
    static BattleEvent LearnMove(std::string move, int partyIndex = -1);

    bool IsMessage() const { return type == Type::Message; }

    // Readable form for logs and test failures, e.g. "[HP player 12]".
    std::string ToString() const;
};

using BattleEvents = std::vector<BattleEvent>;

// The text of every Message event, one per line.
std::string MessagesText(const BattleEvents& events);
