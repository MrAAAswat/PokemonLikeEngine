// BattleUI: the command menu (Fight / Bag / Pokemon / Run), the move menu and
// the "forget a move?" prompt.
#include "BattleUI.hpp"
#include "Util/Input.hpp"
#include "Util/Keycode.hpp"
#include <algorithm>

// Up/down and left/right on a 2x2 grid (the command menu and the move box).
void BattleUI::MoveGridCursor() {
    if (Util::Input::IsKeyDown(Util::Keycode::UP) || Util::Input::IsKeyDown(Util::Keycode::DOWN)) {
        m_CursorIndex = (m_CursorIndex + 2) % 4;
        UpdateCursorPosition();
    }
    else if (Util::Input::IsKeyDown(Util::Keycode::LEFT) || Util::Input::IsKeyDown(Util::Keycode::RIGHT)) {
        if (m_CursorIndex % 2 == 0) m_CursorIndex++; else m_CursorIndex--;
        UpdateCursorPosition();
    }
}

// ==========================================
// COMMAND MENU
// ==========================================

bool BattleUI::UpdateMainMenu() {
    MoveGridCursor();
    if (!Util::Input::IsKeyDown(Util::Keycode::Z)) return false;

    switch (m_CursorIndex) {
        case 0:   // FIGHT
            if (!m_PlayerPokemon->HasUsableMove()) {
                RunPlayerMove(-1);   // no PP anywhere: Struggle
                return true;
            }
            m_UIState     = UIState::MOVE_MENU;
            m_CursorIndex = 0;
            RefreshMoveTexts();
            UpdateCursorPosition();
            UpdateMoveInfo();
            return false;

        case 1:   // BAG
            if (!m_Player || !m_InventoryMenu) return true;
            OpenBag();
            return false;

        case 2:   // POKEMON
            m_UIState = UIState::POKEMON_MENU;
            m_PokemonMenu->Show(m_Player->GetParty());
            return false;

        case 3:   // RUN
            TryRun();
            return false;
    }
    return false;
}

void BattleUI::TryRun() {
    m_DialogueQueue.clear();

    // BattleManager decides; a failed escape includes the enemy's move.
    BattleManager::TurnResult result = m_BattleLogic->TryEscape();
    QueueEvents(result.events);
    m_EscapeSuccessful = m_BattleLogic->GetState() ==
                         BattleManager::BattleState::BATTLE_ESCAPED;
    StartMessages();
}

// ==========================================
// MOVE MENU
// ==========================================

bool BattleUI::UpdateMoveMenu() {
    MoveGridCursor();
    UpdateMoveInfo();

    if (Util::Input::IsKeyDown(Util::Keycode::Z) &&
        m_CursorIndex < static_cast<int>(m_PlayerPokemon->GetMoves().size())) {
        RunPlayerMove(m_CursorIndex);
        return true;
    }

    if (Util::Input::IsKeyDown(Util::Keycode::X)) {
        m_UIState     = UIState::MAIN_MENU;
        m_CursorIndex = 0;
        UpdateCursorPosition();
    }
    return false;
}

void BattleUI::RunPlayerMove(int moveIndex) {
    BattleManager::TurnResult result = m_BattleLogic->SelectMove(moveIndex);
    m_AllowEXPAnimation = false;
    m_DialogueQueue.clear();

    QueueEvents(result.events);
    StartMessages();
}

void BattleUI::RefreshMoveTexts() {
    std::shared_ptr<Pokemon> owner = MoveBoxPokemon();
    if (!owner) return;
    auto moves = owner->GetMoves();
    for (size_t i = 0; i < 4; i++) {
        m_MoveTexts[i]->SetText(i < moves.size() ? moves[i] : "-");
    }
}

void BattleUI::UpdateMoveInfo() {
    std::shared_ptr<Pokemon> owner = MoveBoxPokemon();
    if (!owner) return;
    auto moves = owner->GetMoves();

    std::string pp = "--/--";
    std::string type = "-";
    if (m_CursorIndex >= 0 && m_CursorIndex < static_cast<int>(moves.size())) {
        pp = std::to_string(owner->GetMovePP(m_CursorIndex)) + "/" +
             std::to_string(owner->GetMoveMaxPP(m_CursorIndex));
        type = Pokemon::GetTypeName(MoveDatabase::GetMove(moves[m_CursorIndex]).type);
        std::transform(type.begin(), type.end(), type.begin(), ::toupper);
    }
    m_PPText->SetText(pp);
    m_MoveTypeText->SetText(type);

    // move_box.png is 240x48 drawn at 4x around (0, -250).
    // "PP" ends near x=184 and "TYPE/" near x=190 in image pixels.
    m_PPTextObj->m_Transform.translation = {
        (186.0f - 120.0f) * 4.0f + m_PPText->GetSize().x / 2.0f, -250.0f + (24.0f - 16.0f) * 4.0f };
    m_MoveTypeTextObj->m_Transform.translation = {
        (192.0f - 120.0f) * 4.0f + m_MoveTypeText->GetSize().x / 2.0f, -250.0f + (24.0f - 36.0f) * 4.0f };
}

// ==========================================
// "FORGET A MOVE?" PROMPT
// ==========================================

void BattleUI::AskToForgetMove(const BattleEvent& learn) {
    // learn.value >= 0: a benched party member; -1: the active Pokemon.
    m_LearnMoveTarget.reset();
    if (learn.value >= 0) {
        auto& party = m_Player->GetParty();
        if (learn.value < static_cast<int>(party.size())) m_LearnMoveTarget = party[learn.value];
    }
    m_PendingLearnMove  = learn.text;
    m_LearnMoveChoosing = false;
    SetDialogue(MoveBoxPokemon()->GetName() + " wants to learn " + m_PendingLearnMove + ",\n"
                "but it already knows 4 moves.\n"
                "Forget a move?  [Z] Yes  [X] No");
    m_UIState       = UIState::LEARN_MOVE;
    m_TextWaitTimer = 10;
}

void BattleUI::UpdateLearnMove() {
    if (m_TextWaitTimer > 0) {
        m_TextWaitTimer--;
        return;
    }

    if (!m_LearnMoveChoosing) {
        if (Util::Input::IsKeyDown(Util::Keycode::Z)) {
            m_LearnMoveChoosing = true;
            m_CursorIndex = 0;
            RefreshMoveTexts();
            UpdateCursorPosition();
            UpdateMoveInfo();
        } else if (Util::Input::IsKeyDown(Util::Keycode::X)) {
            FinishLearnMove(-1);
        }
        return;
    }

    MoveGridCursor();
    UpdateMoveInfo();

    if (Util::Input::IsKeyDown(Util::Keycode::Z) &&
        m_CursorIndex < static_cast<int>(MoveBoxPokemon()->GetMoves().size())) {
        FinishLearnMove(m_CursorIndex);
    } else if (Util::Input::IsKeyDown(Util::Keycode::X)) {
        FinishLearnMove(-1);
    }
}

void BattleUI::FinishLearnMove(int slot) {
    std::shared_ptr<Pokemon> learner = MoveBoxPokemon();
    const std::string name = learner->GetName();
    std::string text;
    if (slot < 0) {
        text = name + " did not learn " + m_PendingLearnMove + ".";
    } else {
        std::string forgotten = learner->ReplaceMove(slot, m_PendingLearnMove);
        text = "1, 2, and... Poof!\n" + name + " forgot " + forgotten +
               " and learned " + m_PendingLearnMove + "!";
    }

    // Back to the active Pokemon's moves in the move box.
    m_LearnMoveTarget.reset();
    RefreshMoveTexts();
    m_PendingLearnMove.clear();
    m_LearnMoveChoosing = false;
    SetDialogue(text);
    m_AwaitingAck   = true;
    m_UIState       = UIState::WAITING_TEXT;
    m_TextWaitTimer = 10;
}
