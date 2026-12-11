// BattleUI: the party menu in battle — switching Pokemon, or choosing who gets
// an item from the bag.
#include "BattleUI.hpp"

bool BattleUI::UpdatePokemonMenu() {
    if (!m_PokemonMenu->Update()) return false;   // still choosing

    if (!m_PokemonMenu->WasActionSelected()) {
        // X/ESC — cancel. Not allowed while the active Pokemon has
        // fainted: the player must send out another one.
        if (m_PlayerPokemon->IsFainted() && !m_IsTargetingForItem) return true;
        m_PokemonMenu->Hide();
        if (m_IsTargetingForItem) {
            m_IsTargetingForItem = false;
            m_PendingItem.clear();
        }
        m_UIState = UIState::MAIN_MENU;
        m_CursorIndex = 2;
        UpdateCursorPosition();
        SetDialogue("What will you do?");
        return false;
    }

    // Z was pressed — handle selection
    int selectedIdx = m_PokemonMenu->GetSelectedIndex();
    auto party = m_Player->GetParty();
    if (selectedIdx < 0 || selectedIdx >= static_cast<int>(party.size())) return true;
    auto selectedPokemon = party[selectedIdx];
    if (!selectedPokemon) return true;

    if (m_IsTargetingForItem) {
        UseItemOn(selectedPokemon);
        return true;
    }
    return !SwitchTo(selectedPokemon);
}

void BattleUI::UseItemOn(const std::shared_ptr<Pokemon>& target) {
    m_PokemonMenu->Hide();
    m_DialogueQueue.clear();

    if (target->IsFainted()) {
        QueueMessage(target->GetName() + " is fainted!");
    } else {
        m_BattleLogic->UseItem(m_Player, target, m_PendingItem);
        QueueEvents(m_BattleLogic->TakePendingEvents());

        // Using an item takes the turn, so the enemy acts (only if it worked)
        if (m_BattleLogic->GetState() == BattleManager::BattleState::EXECUTING_ENEMY_TURN) {
            m_BattleLogic->SetState(BattleManager::BattleState::SELECTING_ACTION);
            BattleManager::TurnResult enemyResult = m_BattleLogic->ExecuteEnemyMove();
            QueueEvents(enemyResult.events);
        }

        if (m_DialogueQueue.empty())
            QueueMessage("Used " + m_PendingItem + "!");
    }

    m_IsTargetingForItem = false;
    m_PendingItem.clear();
    StartMessages();
}

bool BattleUI::SwitchTo(const std::shared_ptr<Pokemon>& next) {
    if (next->GetCurrentHP() <= 0) return false;
    if (next == m_PlayerPokemon) return false;

    m_PokemonMenu->Hide();
    m_DialogueQueue.clear();
    bool wasFainted = (m_PlayerPokemon->GetCurrentHP() <= 0);
    if (!wasFainted) QueueMessage("Come back, " + m_PlayerPokemon->GetName() + "!");
    QueueMessage("Go! " + next->GetName() + "!");

    m_PlayerPokemon = next;
    m_BattleLogic->SetPlayerPokemon(m_PlayerPokemon);

    RefreshPlayerSprite();
    m_PlayerSprite->SetVisible(true);
    RefreshPanels();

    float startPct = (float)m_PlayerPokemon->GetCurrentHP() / m_PlayerPokemon->GetMaxHP();
    m_Animator->ResetState(BattleSide::PLAYER);
    m_Animator->AnimateHPDrain(BattleSide::PLAYER, startPct, startPct);

    // Switching out a healthy Pokemon costs the turn.
    if (!wasFainted) {
        BattleManager::TurnResult enemyResult = m_BattleLogic->ExecuteEnemyMove();
        QueueEvents(enemyResult.events);
    }

    StartMessages();
    return true;
}
