#pragma once
#include <string>
#include <unordered_map>
#include <nlohmann/json.hpp>
#include "Map.hpp"   // for ItemProperties (or move the struct here)
#include "Pokemon.hpp"

// What an item does when used, read from the "effect" object in items.json.
enum class ItemEffectType {
    NONE,       // not usable (key items, unknown)
    HEAL,       // restore `amount` HP (-1 = full)
    CURE,       // remove `cures` (or any status when `curesAll`)
    LEVEL_UP,   // raise the level by `amount`
    CATCH       // Poke Ball with catch-rate `multiplier`
};

struct ItemEffect {
    ItemEffectType  type       = ItemEffectType::NONE;
    int             amount     = 0;
    float           multiplier = 1.0f;
    StatusCondition cures      = StatusCondition::NONE;
    bool            curesAll   = false;
};

class ItemDatabase {
public:
    static void Load(const std::string& jsonPath);
    static const ItemProperties& GetProperties(const std::string& name);
    static const ItemEffect& GetEffect(const std::string& name);

    static bool IsUsableInBattle(const std::string& name) { return GetEffect(name).type != ItemEffectType::NONE; }
    static bool IsBall(const std::string& name)           { return GetEffect(name).type == ItemEffectType::CATCH; }
    // Items the player can use on a Pokemon from the overworld bag.
    static bool IsUsableOutsideBattle(const std::string& name) {
        ItemEffectType t = GetEffect(name).type;
        return t == ItemEffectType::HEAL || t == ItemEffectType::CURE || t == ItemEffectType::LEVEL_UP;
    }

private:
    static ItemEffect ParseEffect(const nlohmann::json& entry);

    inline static std::unordered_map<std::string, ItemProperties> s_Database;
    inline static std::unordered_map<std::string, ItemEffect>     s_Effects;
};
