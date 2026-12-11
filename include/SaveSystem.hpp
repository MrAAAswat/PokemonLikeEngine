#pragma once
#include "Character.hpp"   // InventoryData
#include "ResourcePaths.hpp"
#include "GameFlags.hpp"
#include "Item.hpp"
#include "Pokemon.hpp"
#include "PokemonDatabase.hpp"
#include "Util/Logger.hpp"
#include <fstream>
#include <string>
#include <filesystem>
#include <vector>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace SaveSystem {

    const std::string SAVE_PATH = "savegame.json";
    constexpr int MAX_SAVE_SLOTS = 3;
    const std::string SAVE_SLOT_PREFIX = "save_slot";

    // Full path of save slot `slot` (0-based) in the per-user folder.
    inline std::string SlotPath(int slot) {
        return ResourcePaths::UserFile(SAVE_SLOT_PREFIX + "_" + std::to_string(slot) + ".json");
    }

    struct GameState {
        std::string mapPath;
        int gridX;
        int gridY;
        int direction;
        int money = 0;  
        std::unordered_map<std::string, InventoryData> inventory;
        std::unordered_set<std::string> lootedItems;
        std::vector<std::shared_ptr<Pokemon>> party;
        std::vector<std::shared_ptr<Pokemon>> pcBox;

        std::string lastHealMapPath;
        int lastHealX = -1;
        int lastHealY = -1; 
    };

    inline std::string ToRelativeMapPath(const std::string& fullPath) {
        if (fullPath.empty()) return fullPath;
        const std::string& resDir = ResourcePaths::Root();
        if (fullPath.rfind(resDir, 0) == 0) {
            std::string rel = fullPath.substr(resDir.length());
            while (!rel.empty() && (rel[0] == '/' || rel[0] == '\\'))
                rel.erase(0, 1);
            return rel;
        }
        return fullPath;
    }

    inline std::string ToAbsoluteMapPath(const std::string& storedPath) {
        if (storedPath.empty()) return storedPath;
        if (!storedPath.empty() &&
            (storedPath[0] == '/' || storedPath[0] == '\\' ||
             (storedPath.size() >= 2 && storedPath[1] == ':')))
            return storedPath;
        if (storedPath.find("GENERATED_CAVE") == 0)
            return storedPath;
        return ResourcePaths::Root() + "/" + storedPath;
    }

    // ------------------------------------------------------------------
    // Pokemon <-> JSON
    // ------------------------------------------------------------------
    inline json PokemonToJson(const Pokemon& p) {
        json pkmnJson;
        pkmnJson["name"]       = p.GetName();
        pkmnJson["level"]      = p.GetLevel();
        pkmnJson["currentHp"]  = p.GetCurrentHP();
        pkmnJson["exp"]        = p.GetCurrentExp();
        pkmnJson["status"]     = static_cast<int>(p.GetStatus());
        pkmnJson["sleepTurns"] = p.GetSleepTurns();
        pkmnJson["heldItem"]   = p.GetHeldItem();
        pkmnJson["caughtBall"] = p.GetCaughtBall();

        pkmnJson["moves"] = json::array();
        const auto moves = p.GetMoves();
        for (int i = 0; i < static_cast<int>(moves.size()); ++i) {
            pkmnJson["moves"].push_back({ {"name", moves[i]}, {"pp", p.GetMovePP(i)} });
        }

        // Only needed for species that are missing from pokemon.json.
        pkmnJson["type1"]     = static_cast<int>(p.GetType1());
        pkmnJson["type2"]     = static_cast<int>(p.GetType2());
        pkmnJson["maxHp"]     = p.GetMaxHP();
        pkmnJson["atk"]       = p.GetAttack();
        pkmnJson["def"]       = p.GetDefense();
        pkmnJson["spa"]       = p.GetSpecialAttack();
        pkmnJson["spd"]       = p.GetSpecialDefense();
        pkmnJson["spe"]       = p.GetSpeed();
        pkmnJson["catchRate"] = p.GetCatchRate();
        return pkmnJson;
    }

    inline std::shared_ptr<Pokemon> PokemonFromJson(const json& pkmnJson) {
        std::string name = pkmnJson.value("name", "Unknown");
        int lvl          = pkmnJson.value("level", 1);

        // Rebuild from species data so stats follow the level formula.
        auto pkmn = PokemonDatabase::CreatePokemon(name, lvl);
        if (!pkmn) {
            // Unknown species: fall back to the stats stored in the save.
            int mhp = pkmnJson.value("maxHp", 10);
            pkmn = std::make_shared<Pokemon>(
                name, lvl,
                static_cast<PokemonType>(pkmnJson.value("type1", 0)),
                static_cast<PokemonType>(pkmnJson.value("type2", 0)),
                mhp, pkmnJson.value("atk", 5), pkmnJson.value("def", 5),
                pkmnJson.value("spa", 5), pkmnJson.value("spd", 5),
                pkmnJson.value("spe", 5), pkmnJson.value("catchRate", 45));
        }

        pkmn->SetCurrentHP(pkmnJson.value("currentHp", pkmn->GetMaxHP()));
        pkmn->SetCurrentExp(pkmnJson.value("exp", 0));
        pkmn->SetStatus(static_cast<StatusCondition>(pkmnJson.value("status", 0)));
        pkmn->SetSleepTurns(pkmnJson.value("sleepTurns", 0));
        pkmn->SetHeldItem(pkmnJson.value("heldItem", ""));
        pkmn->SetCaughtBall(pkmnJson.value("caughtBall", ""));

        if (pkmnJson.contains("moves")) {
            pkmn->ClearMoves();
            for (const auto& move : pkmnJson["moves"]) {
                if (move.is_string()) {                 // old saves: just the name
                    pkmn->LearnMove(move.get<std::string>());
                } else {
                    std::string moveName = move.value("name", "");
                    if (moveName.empty() || !pkmn->LearnMove(moveName)) continue;
                    int slot = static_cast<int>(pkmn->GetMoves().size()) - 1;
                    pkmn->SetMovePP(slot, move.value("pp", pkmn->GetMoveMaxPP(slot)));
                }
            }
        }
        return pkmn;
    }

    // ------------------------------------------------------------------
    // SaveGame
    // ------------------------------------------------------------------
    inline void SaveGame(const GameState& state,
                         const std::string& path = SAVE_PATH) {
        json j;

        j["mapPath"]   = ToRelativeMapPath(state.mapPath);
        j["gridX"]     = state.gridX;
        j["gridY"]     = state.gridY;
        j["direction"] = state.direction;
        j["money"]     = state.money;

        j["lastHealMapPath"] = ToRelativeMapPath(state.lastHealMapPath);
        j["lastHealX"]       = state.lastHealX;
        j["lastHealY"]       = state.lastHealY;

        j["flags"] = json::object();
        for (const auto& [name, value] : GameFlags::Flags)
            j["flags"][name] = value;

        j["lootedItems"] = state.lootedItems;

        j["inventory"] = json::object();
        for (const auto& [itemName, data] : state.inventory) {
            j["inventory"][itemName] = {
                {"quantity", data.quantity},
                {"category", static_cast<int>(data.category)}
            };
        }

        j["party"] = json::array();
        for (const auto& p : state.party)
            if (p) j["party"].push_back(PokemonToJson(*p));

        j["pcBox"] = json::array();
        for (const auto& p : state.pcBox)
            if (p) j["pcBox"].push_back(PokemonToJson(*p));

        std::ofstream outFile(path);
        if (outFile.is_open()) {
            outFile << j.dump(4);
            outFile.close();
            LOG_INFO("Game Saved as JSON: Map={}, Pos={},{}  HealSpot={}",
                     ToRelativeMapPath(state.mapPath), state.gridX, state.gridY,
                     ToRelativeMapPath(state.lastHealMapPath));
        }
    }

    // ------------------------------------------------------------------
    // LoadGame
    // ------------------------------------------------------------------
    inline bool LoadGame(GameState& outState,
                         const std::string& path = SAVE_PATH) {
        if (!std::filesystem::exists(path)) return false;

        std::ifstream inFile(path);
        if (!inFile.is_open()) return false;

        // Read everything into locals first, so a corrupt or truncated file
        // leaves outState and GameFlags untouched.
        GameState state;
        std::unordered_map<std::string, bool> flags;
        try {
            json j;
            inFile >> j;
            if (!j.is_object()) {
                LOG_ERROR("Save file {} is not a JSON object; ignoring it", path);
                return false;
            }

            state.mapPath   = ToAbsoluteMapPath(j.value("mapPath", ""));
            state.gridX     = j.value("gridX", 0);
            state.gridY     = j.value("gridY", 0);
            state.direction = j.value("direction", 0);
            state.money     = j.value("money", 0);

            state.lastHealMapPath = ToAbsoluteMapPath(j.value("lastHealMapPath", ""));
            state.lastHealX = j.value("lastHealX", -1);
            state.lastHealY = j.value("lastHealY", -1);

            if (j.contains("flags")) {
                for (auto& [key, value] : j["flags"].items())
                    flags[key] = value.get<bool>();
            }

            // Looted items are stored relative; convert back to absolute paths.
            if (j.contains("lootedItems")) {
                for (const auto& item : j["lootedItems"])
                    state.lootedItems.insert(ToAbsoluteMapPath(item.get<std::string>()));
            }

            if (j.contains("inventory")) {
                for (auto& [key, value] : j["inventory"].items()) {
                    state.inventory[key].quantity = value["quantity"].get<int>();
                    state.inventory[key].category = static_cast<ItemCategory>(
                        value["category"].get<int>());
                }
            }

            if (j.contains("party")) {
                for (const auto& pkmnJson : j["party"])
                    state.party.push_back(PokemonFromJson(pkmnJson));
            }

            if (j.contains("pcBox")) {
                for (const auto& pkmnJson : j["pcBox"])
                    state.pcBox.push_back(PokemonFromJson(pkmnJson));
            }
        } catch (const json::exception& e) {
            LOG_ERROR("Save file {} is corrupt ({}); ignoring it", path, e.what());
            return false;
        }

        for (const auto& [key, value] : flags) GameFlags::Set(key, value);
        outState = std::move(state);
        return true;
    }

} // namespace SaveSystem