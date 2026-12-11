#include "ItemDatabase.hpp"
#include "ResourcePaths.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include "Util/Logger.hpp"
#include "Map.hpp"              // for Map::StringToCategory
#include "GameConfig.hpp"       // if PROP_DIR is defined there; if not, define it yourself

using json = nlohmann::json;    // <-- allow bare 'json'

// If PROP_DIR is not defined anywhere, define it here.
// It should match the folder where item textures are stored.
#ifndef PROP_DIR
#define PROP_DIR ResourcePaths::Root() + "/items/"
#endif

void ItemDatabase::Load(const std::string& jsonPath) {
    std::ifstream file(jsonPath);
    if (!file.is_open()) {
        LOG_ERROR("ItemDatabase: could not open '{}'", jsonPath);
        return;
    }

    json root;
    file >> root;

    for (const auto& entry : root["items"]) {
        ItemProperties props;
        props.texturePath = PROP_DIR + entry["texture"].get<std::string>();
        props.shopTexturePath = PROP_DIR + entry.value("shopTexture", ""); 
        props.name        = entry["name"].get<std::string>();
        props.category    = Map::StringToCategory(entry.value("category", "GENERAL"));
        props.zIndex      = entry.value("zIndex", 0.5f);
        props.buyPrice    = entry.value("buyPrice", 0);
        props.sellPrice   = entry.value("sellPrice", 0);

        s_Database[props.name] = props;
        s_Effects[props.name]  = ParseEffect(entry);
    }
    LOG_INFO("ItemDatabase loaded {} items", s_Database.size());
}

// "effect": { "type": "HEAL", "amount": 20 }
//           { "type": "CURE", "status": "POISON" }   ("ALL" cures any status)
//           { "type": "LEVEL_UP", "amount": 1 }
//           { "type": "CATCH", "multiplier": 1.5 }
ItemEffect ItemDatabase::ParseEffect(const json& entry) {
    ItemEffect effect;
    if (!entry.contains("effect") || !entry["effect"].is_object()) return effect;

    const json& e = entry["effect"];
    const std::string type = e.value("type", "NONE");
    effect.amount     = e.value("amount", 0);
    effect.multiplier = e.value("multiplier", 1.0f);

    if (type == "HEAL") {
        effect.type = ItemEffectType::HEAL;
    } else if (type == "CURE") {
        effect.type = ItemEffectType::CURE;
        const std::string status = e.value("status", "ALL");
        effect.curesAll = (status == "ALL");
        effect.cures    = Pokemon::StatusFromString(status);
        if (!effect.curesAll && effect.cures == StatusCondition::NONE) {
            LOG_WARN("ItemDatabase: '{}' cures unknown status '{}'", entry.value("name", "?"), status);
            effect.type = ItemEffectType::NONE;
        }
    } else if (type == "LEVEL_UP") {
        effect.type = ItemEffectType::LEVEL_UP;
        if (effect.amount <= 0) effect.amount = 1;
    } else if (type == "CATCH") {
        effect.type = ItemEffectType::CATCH;
    } else if (type != "NONE") {
        LOG_WARN("ItemDatabase: '{}' has unknown effect type '{}'", entry.value("name", "?"), type);
    }
    return effect;
}

const ItemEffect& ItemDatabase::GetEffect(const std::string& name) {
    static const ItemEffect none;
    auto it = s_Effects.find(name);
    return (it != s_Effects.end()) ? it->second : none;
}

const ItemProperties& ItemDatabase::GetProperties(const std::string& name) {
    static ItemProperties empty;
    auto it = s_Database.find(name);
    return (it != s_Database.end()) ? it->second : empty;
}