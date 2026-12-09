#pragma once
#include <string>
#include <memory>
#include <vector>
#include "Pokemon.hpp"
#include "Character.hpp"

namespace ItemHelper {
    struct UseResult {
        bool success = false;          // true if the item was used up
        std::string message;           // what to show the player
        std::vector<int> levelsGained; // levels reached (LEVEL_UP items)
    };

    // Applies a non-ball item to `target` using its effect from items.json.
    // The item is only removed from the bag when it actually does something.
    UseResult ApplyEffect(std::shared_ptr<Character> player,
                          std::shared_ptr<Pokemon> target,
                          const std::string& itemName);
}
