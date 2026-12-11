#include "BattleEvent.hpp"
#include <utility>

BattleEvent BattleEvent::Message(std::string line) {
    BattleEvent e;
    e.type = Type::Message;
    e.text = std::move(line);
    return e;
}

BattleEvent BattleEvent::Animation(std::string animationKey, bool targetIsPlayer) {
    BattleEvent e;
    e.type = Type::PlayAnimation;
    e.text = std::move(animationKey);
    e.playerSide = targetIsPlayer;
    return e;
}

BattleEvent BattleEvent::Hp(bool playerSide, int hp) {
    BattleEvent e;
    e.type = Type::HpChanged;
    e.playerSide = playerSide;
    e.value = hp;
    return e;
}

BattleEvent BattleEvent::LevelUp() {
    BattleEvent e;
    e.type = Type::LevelUp;
    return e;
}

BattleEvent BattleEvent::RefreshPlayer() {
    BattleEvent e;
    e.type = Type::RefreshPlayer;
    return e;
}

BattleEvent BattleEvent::LearnMove(std::string move, int partyIndex) {
    BattleEvent e;
    e.type = Type::LearnMove;
    e.text = std::move(move);
    e.value = partyIndex;
    return e;
}

std::string BattleEvent::ToString() const {
    const char* side = playerSide ? "player" : "enemy";
    switch (type) {
        case Type::Message:       return text;
        case Type::PlayAnimation: return "[ANIM " + text + " -> " + side + "]";
        case Type::HpChanged:     return "[HP " + std::string(side) + " " + std::to_string(value) + "]";
        case Type::LevelUp:       return "[LEVEL_UP]";
        case Type::RefreshPlayer: return "[REFRESH_PLAYER]";
        case Type::LearnMove:     return "[LEARN_MOVE " + text + " party " + std::to_string(value) + "]";
    }
    return "[?]";
}

std::string MessagesText(const BattleEvents& events) {
    std::string out;
    for (const auto& e : events) {
        if (!e.IsMessage()) continue;
        if (!out.empty()) out += "\n";
        out += e.text;
    }
    return out;
}
