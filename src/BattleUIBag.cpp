// BattleUI: the bag, throwing a ball and the catch animation.
#include "BattleUI.hpp"
#include "Util/Input.hpp"
#include "Util/Keycode.hpp"
#include "Util/Logger.hpp"
#include <map>

void BattleUI::OpenBag() {
    m_UIState = UIState::BAG_MENU;
    std::map<ItemCategory, std::vector<std::pair<std::string, int>>> categorized;
    for (const auto& [name, data] : m_Player->GetInventory())
        if (data.quantity > 0)
            categorized[data.category].push_back({name, data.quantity});
    m_InventoryMenu->Show(categorized, ItemDatabase::GetProperties);
    m_CursorIndex = 0;
    UpdateCursorPosition();
}

bool BattleUI::UpdateBagMenu() {
    // Navigation/close runs first, but we block Z from reaching it
    if (!Util::Input::IsKeyDown(Util::Keycode::Z)) {
        if (m_InventoryMenu->Update()) {
            m_InventoryMenu->Hide();
            m_UIState = UIState::MAIN_MENU;
            m_CursorIndex = 1;
            UpdateCursorPosition();
            return true;
        }
        return false;
    }

    // Z is handled exclusively here — never leaks into InventoryMenu::Update()
    std::string selectedItem = m_InventoryMenu->GetSelectedItem();
    LOG_INFO("[BAG_MENU] Z pressed, selected: '{}'", selectedItem);

    // Eat the input regardless, so the menu can't also react to it
    if (selectedItem.empty() || !IsUsableInBattle(selectedItem)) return true;

    m_InventoryMenu->Hide();
    if (ItemDatabase::IsBall(selectedItem)) {
        ThrowBall(selectedItem);
    } else {
        // Potions and the like: choose who gets it (UpdatePokemonMenu)
        m_PendingItem = selectedItem;
        m_IsTargetingForItem = true;
        m_PokemonMenu->Show(m_Player->GetParty());
        m_UIState = UIState::POKEMON_MENU;
    }
    return true;
}

void BattleUI::ThrowBall(const std::string& ball) {
    // Trainers' Pokemon can't be caught: refuse before the ball is used up
    // or the throw animation starts.
    if (!m_BattleLogic->IsWildBattle()) {
        m_DialogueQueue.clear();
        QueueMessage("The trainer blocked the ball!");
        QueueMessage("You can't catch a trainer's Pokemon!");
        StartMessages();
        return;
    }

    m_PendingBall = ball;
    m_DialogueQueue.clear();
    m_BattleLogic->UseItem(m_Player, m_EnemyPokemon, ball);
    m_Player->RemoveItem(ball, 1);
    const bool caught = (m_BattleLogic->GetState() == BattleManager::BattleState::BATTLE_WON);

    // The result is shown once the animation ends (UpdateCatchAnimation).
    m_PokeballAnimator->StartCatch({-270.0f, -50.0f}, {400.0f, 150.0f}, caught, m_EnemySprite, ball);
    m_UIState = UIState::CATCH_ANIMATION;
}

void BattleUI::UpdateCatchAnimation() {
    // The animator returns true only when fully finished
    if (!m_PokeballAnimator->Update()) return;

    // NOW drain messages from BattleManager (they were queued during UseItem)
    bool sentToPC = false;
    if (m_PokeballAnimator->CatchSucceeded()) {
        m_EnemyPokemon->SetCaughtBall(m_PendingBall);
        sentToPC = !m_Player->ReceivePokemon(m_EnemyPokemon);
    }
    QueueEvents(m_BattleLogic->TakePendingEvents());
    if (sentToPC) {
        QueueMessage("Your party is full. " + m_EnemyPokemon->GetName() + " was sent to the PC!");
    }

    // Fallback if queue empty (safety)
    if (m_DialogueQueue.empty()) {
        if (m_PokeballAnimator->CatchSucceeded())
            QueueMessage("Gotcha! " + m_EnemyPokemon->GetName() + " was caught!");
        else
            QueueMessage("Oh no! The wild Pokémon broke free!");
    }

    // If catch failed, enemy gets a free attack
    if (!m_PokeballAnimator->CatchSucceeded()) {
        m_EnemySprite->SetVisible(true);
        BattleManager::TurnResult enemyResult = m_BattleLogic->ExecuteEnemyMove();
        m_BattleLogic->SetState(BattleManager::BattleState::SELECTING_ACTION);
        QueueEvents(enemyResult.events);
    }

    StartMessages();
}
