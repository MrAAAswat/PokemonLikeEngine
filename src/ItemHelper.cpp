#include "ItemHelper.hpp"
#include "ItemDatabase.hpp"
#include "Util/Logger.hpp"
#include <algorithm>

namespace ItemHelper {

namespace {
    std::string CureMessage(const Pokemon& target, StatusCondition status) {
        switch (status) {
            case StatusCondition::POISON:    return target.GetName() + " was cured of poison!";
            case StatusCondition::PARALYSIS: return target.GetName() + " was cured of paralysis!";
            case StatusCondition::BURN:      return target.GetName() + "'s burn was healed!";
            case StatusCondition::FREEZE:    return target.GetName() + " thawed out!";
            case StatusCondition::SLEEP:     return target.GetName() + " woke up!";
            default:                         return target.GetName() + " is healthy!";
        }
    }

    UseResult Fail(const std::string& message) { return {false, message, {}}; }
}

UseResult ApplyEffect(std::shared_ptr<Character> player,
                      std::shared_ptr<Pokemon> target,
                      const std::string& itemName) {
    if (player->GetItemCount(itemName) <= 0) {
        return Fail("You don't have any " + itemName + "!");
    }
    if (!target) {
        return Fail("No target selected!");
    }
    if (target->IsFainted()) {
        return Fail(target->GetName() + " is fainted! It won't have any effect.");
    }

    const ItemEffect& effect = ItemDatabase::GetEffect(itemName);
    switch (effect.type) {
        case ItemEffectType::HEAL: {
            if (target->GetCurrentHP() >= target->GetMaxHP()) {
                return Fail("It won't have any effect.");
            }
            player->RemoveItem(itemName, 1);
            int before = target->GetCurrentHP();
            target->Heal(effect.amount < 0 ? target->GetMaxHP() : effect.amount);
            int restored = target->GetCurrentHP() - before;
            return {true, target->GetName() + "'s HP was restored by " + std::to_string(restored) + " points!", {}};
        }

        case ItemEffectType::CURE: {
            StatusCondition status = target->GetStatus();
            bool cures = (status != StatusCondition::NONE) &&
                         (effect.curesAll || effect.cures == status);
            if (!cures) {
                return Fail("It won't have any effect.");
            }
            player->RemoveItem(itemName, 1);
            target->CureStatus();
            return {true, CureMessage(*target, status), {}};
        }

        case ItemEffectType::LEVEL_UP: {
            // Give exactly the EXP needed for each level, so leftover EXP is kept.
            std::vector<int> levels;
            for (int i = 0; i < effect.amount; ++i) {
                int needed = target->GetExpToNextLevel() - target->GetCurrentExp();
                std::vector<int> reached = target->GainExp(std::max(1, needed));
                if (reached.empty()) break;   // already at the max level
                levels.insert(levels.end(), reached.begin(), reached.end());
            }
            if (levels.empty()) {
                return Fail("It won't have any effect.");
            }
            player->RemoveItem(itemName, 1);
            // The battle text adds the "grew to Lv." lines and new moves.
            return {true, "Used " + itemName + " on " + target->GetName() + "!", levels};
        }

        case ItemEffectType::CATCH:
            return Fail("You can only throw that at a wild Pokemon!");

        case ItemEffectType::NONE:
        default:
            LOG_WARN("[ItemHelper] '{}' has no effect defined in items.json.", itemName);
            return Fail("That item can't be used here.");
    }
}

} // namespace ItemHelper
