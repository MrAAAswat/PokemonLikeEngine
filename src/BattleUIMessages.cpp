// BattleUI: the queue of battle events (text, animations, HP bars, level-ups)
// and what happens when it runs out (next turn, next trainer Pokemon, win, loss).
#include "BattleUI.hpp"
#include "PokemonDatabase.hpp"
#include "Util/Input.hpp"
#include "Util/Keycode.hpp"
#include "Util/Logger.hpp"
#include <algorithm>
#include <sstream>

// ==========================================
// QUEUE
// ==========================================

void BattleUI::StartMessages() {
    m_UIState       = UIState::WAITING_TEXT;
    m_TextWaitTimer = 15;
    ProcessNextMessage();
}

void BattleUI::PushFront(const std::string& line) {
    m_DialogueQueue.push_front(BattleEvent::Message(line));
}

void BattleUI::QueueMessage(const std::string& text) {
    // One event per line, so a message with '\n' still waits for Z per line.
    std::stringstream ss(text);
    std::string line;
    while (std::getline(ss, line, '\n'))
        if (!line.empty()) m_DialogueQueue.push_back(BattleEvent::Message(line));
}

void BattleUI::QueueEvents(const BattleEvents& events) {
    for (const auto& e : events) {
        if (e.IsMessage()) QueueMessage(e.text);
        else m_DialogueQueue.push_back(e);
    }
}

bool BattleUI::QueueEvolutions() {
    bool any = false;
    for (auto& p : m_Player->GetParty()) {
        if (!p || !p->CanEvolve()) continue;
        p->ClearEvolutionCheck();
        if (p->IsFainted()) continue;

        std::string oldName = p->GetName();
        if (!PokemonDatabase::Evolve(*p)) continue;

        any = true;
        QueueMessage("What? " + oldName + " is evolving!");
        if (p == m_PlayerPokemon) m_DialogueQueue.push_back(BattleEvent::RefreshPlayer());
        QueueMessage("Congratulations! Your " + oldName + " evolved into " + p->GetName() + "!");
    }
    return any;
}

// ==========================================
// WAITING_TEXT STATE
// ==========================================

bool BattleUI::UpdateWaitingText() {
    // ── Escape ───────────────────────────────────────────────────────
    if (m_EscapeSuccessful) {
        // Escape is neither a win nor a loss — both flags stay false
        if (m_TextWaitTimer > 0) {
            m_TextWaitTimer--;
            return true;                     // keep showing the message
        }
        m_PlayerWon  = false;
        m_PlayerLost = false;
        m_BattleOver = true;
        m_IsTrainerBattle = false;
        Hide();
        return true;
    }

    // ── Animation lock ────────────────────────────────────────────────
    if (m_IsMoveAnimating) {
        m_MoveAnimatingTimeout++;
        if (m_MoveAnimatingTimeout > 300) {
            LOG_WARN("[BattleUI] Animation timeout — forcing unlock.");
            m_IsMoveAnimating = false;
        }
        return true;
    }
    m_MoveAnimatingTimeout = 0;

    if (m_DialogueQueue.empty()) {
        FinishMessages();
        return true;
    }

    // ── Animations, HP bars, level-ups, move learning ──────────────────
    const BattleEvent next = m_DialogueQueue.front();
    if (!next.IsMessage()) {
        PlayEvent(next);
        return true;
    }

    // ── Text: wait for animations / timer, then wait for Z ─────────────
    if (m_Animator->IsBusy() || m_IsMoveAnimating || m_TextWaitTimer > 0) {
        if (m_TextWaitTimer > 0) m_TextWaitTimer--;
        return true;
    }

    if (Util::Input::IsKeyDown(Util::Keycode::Z)) {
        m_TextWaitTimer = 10;
        ProcessNextMessage();
    }
    return false;
}

void BattleUI::PlayEvent(const BattleEvent& next) {
    switch (next.type) {
        // Level-up or evolution: update level, name panel and the HP bar for the new max HP
        case BattleEvent::Type::LevelUp:
        case BattleEvent::Type::RefreshPlayer: {
            m_DialogueQueue.pop_front();
            if (next.type == BattleEvent::Type::RefreshPlayer) RefreshPlayerSprite();
            RefreshPanels();
            float pct = (float)m_PlayerPokemon->GetCurrentHP() / std::max(1, m_PlayerPokemon->GetMaxHP());
            m_Animator->AnimateHPDrain(BattleSide::PLAYER, pct, pct);
            return;
        }

        // New move but four already known: ask which one to forget
        case BattleEvent::Type::LearnMove:
            // Wait for Z on the previous line first, like a normal message.
            if (m_Animator->IsBusy() || m_IsMoveAnimating || m_TextWaitTimer > 0) {
                if (m_TextWaitTimer > 0) m_TextWaitTimer--;
                return;
            }
            if (!Util::Input::IsKeyDown(Util::Keycode::Z)) return;
            m_DialogueQueue.pop_front();
            AskToForgetMove(next);
            return;

        case BattleEvent::Type::PlayAnimation: {
            m_DialogueQueue.pop_front();
            std::string animName = next.text;
            if (next.playerSide && animName.rfind("Move:", 0) == 0)
                animName = "OppMove:" + animName.substr(5);

            const BattleAnimDef* animDef = AnimationLibrary::Get().Find(animName);
            if (animDef) {
                m_IsMoveAnimating = true;
                BattleSide side = next.playerSide ? BattleSide::PLAYER : BattleSide::ENEMY;

                static constexpr float SPRITE_SCALE    = 3.5f;
                static constexpr float SPRITE_HEIGHT   = 64.0f;
                static constexpr float BODY_CENTER_OFF = (SPRITE_HEIGHT * SPRITE_SCALE) * 0.5f;

                glm::vec2 playerPos = {
                    m_PlayerSprite->m_Transform.translation.x,
                    m_PlayerSprite->m_Transform.translation.y + BODY_CENTER_OFF
                };
                glm::vec2 enemyPos = {
                    m_EnemySprite->m_Transform.translation.x,
                    m_EnemySprite->m_Transform.translation.y + BODY_CENTER_OFF
                };

                m_Animator->PlayAttackEffect(*animDef, side, playerPos, enemyPos, [this]() {
                    m_IsMoveAnimating = false;
                    m_TextWaitTimer   = 15;
                    ProcessNextMessage();
                });
            }
            return;
        }

        case BattleEvent::Type::HpChanged: {
            m_DialogueQueue.pop_front();
            const float targetHP = static_cast<float>(next.value);
            if (!next.playerSide) {
                float pct = targetHP / m_EnemyPokemon->GetMaxHP();
                m_Animator->AnimateHPDrain(BattleSide::ENEMY, m_DisplayEnemyHPPercent, pct);
                if (targetHP <= 0) m_Animator->PlayFaint(BattleSide::ENEMY);
            } else {
                float pct = targetHP / m_PlayerPokemon->GetMaxHP();
                m_Animator->AnimateHPDrain(BattleSide::PLAYER, m_DisplayPlayerHPPercent, pct);
                if (targetHP <= 0) m_Animator->PlayFaint(BattleSide::PLAYER);
            }
            return;
        }

        case BattleEvent::Type::Message:
            return;   // shown by ProcessNextMessage
    }
}

void BattleUI::ProcessNextMessage() {
    if (m_DialogueQueue.empty()) {
        m_UIState = UIState::MAIN_MENU;
        m_CursorIndex = 0;
        UpdateCursorPosition();
        SetDialogue("What will you do?");
        return;
    }

    // Anything but a text line is handled by the WAITING_TEXT state.
    if (!m_DialogueQueue.front().IsMessage()) {
        m_UIState = UIState::WAITING_TEXT;
        return;
    }

    std::string text = m_DialogueQueue.front().text;
    m_DialogueQueue.pop_front();

    // --- Aesthetic Spritework (Lunge/Shake) ---
    if (text.find("used") != std::string::npos) {
        if (text.find(m_EnemyPokemon->GetName()) != std::string::npos) {
            m_Animator->LungeSprite(BattleSide::ENEMY);
            m_Animator->ShakeSprite(BattleSide::PLAYER);
        } else {
            m_Animator->LungeSprite(BattleSide::PLAYER);
            m_Animator->ShakeSprite(BattleSide::ENEMY);
        }
    }

    // --- EXP Visual Flag ---
    if (text.find("EXP") != std::string::npos || text.find("gained") != std::string::npos) {
        m_AllowEXPAnimation = true;
    }

    // --- Status badges change on the line that announces them ---
    static const char* statusWords[] = {
        "poisoned", "burned", "burn was", "paralyzed", "paralysis", "asleep",
        "frozen", "woke up", "thawed", "cured", "fainted"
    };
    for (const char* word : statusWords) {
        if (text.find(word) != std::string::npos) { RefreshPanels(); break; }
    }

    SetDialogue(text);
    m_AwaitingAck = true;
    m_UIState = UIState::WAITING_TEXT;
}

// ==========================================
// END OF THE QUEUE: NEXT TURN, WIN OR LOSS
// ==========================================

void BattleUI::FinishMessages() {
    if (m_Animator->IsBusy()) return;

    // Let the player read the last line before moving on.
    if (m_AwaitingAck) {
        if (m_TextWaitTimer > 0) { m_TextWaitTimer--; return; }
        if (!Util::Input::IsKeyDown(Util::Keycode::Z)) return;
        m_AwaitingAck = false;
    }

    auto state = m_BattleLogic->GetState();

    // Bulletproof HP override
    if (m_EnemyPokemon->GetCurrentHP() <= 0)
        state = BattleManager::BattleState::BATTLE_WON;
    else if (m_PlayerPokemon->GetCurrentHP() <= 0)
        state = BattleManager::BattleState::BATTLE_LOST;

    if (state == BattleManager::BattleState::BATTLE_WON) {
        // A trainer with Pokemon left isn't beaten yet
        if (m_IsTrainerBattle && m_CurrentEnemyIndex + 1 < static_cast<int>(m_EnemyTeam.size())) {
            SendOutNextTrainerPokemon();
            return;
        }
        if (m_IsTrainerBattle) m_CurrentEnemyIndex++;

        // ── Evolutions happen once the battle is won ─────────────
        if (!m_EvolutionChecked) {
            m_EvolutionChecked = true;
            if (QueueEvolutions()) {
                StartMessages();
                return;
            }
        }

        // ── Win: wild OR all trainer Pokémon defeated ─────────────
        m_PlayerWon  = true;
        m_PlayerLost = false;
        m_BattleOver = true;
        m_IsTrainerBattle = false;
        if (!m_BattleFlag.empty()) {
            GameFlags::Set(m_BattleFlag, true);
        }
        Hide();
    }
    else if (state == BattleManager::BattleState::BATTLE_LOST) {
        bool hasSurvivor = false;
        for (auto& p : m_Player->GetParty())
            if (p->GetCurrentHP() > 0) { hasSurvivor = true; break; }

        if (hasSurvivor) {
            // Force a switch — not a full loss yet
            m_UIState = UIState::POKEMON_MENU;
            m_PokemonMenu->Show(m_Player->GetParty());
            return;
        }

        // ── Loss: no Pokémon remaining ─────────────────────────────
        m_PlayerWon  = false;
        m_PlayerLost = true;
        m_BattleOver = true;
        m_IsTrainerBattle = false;
        Hide();
    }
    else {
        // Normal turn end — back to main menu
        SetDialogue("What will you do?");
        m_UIState     = UIState::MAIN_MENU;
        m_CursorIndex = 0;
        UpdateCursorPosition();
    }
}

void BattleUI::SendOutNextTrainerPokemon() {
    m_CurrentEnemyIndex++;
    m_EnemyPokemon = m_EnemyTeam[m_CurrentEnemyIndex];

    m_Animator->ResetState(BattleSide::ENEMY);
    m_Animator->AnimateHPDrain(BattleSide::ENEMY, 1.0f, 1.0f, 1.0f);
    RefreshEnemySprite();
    m_EnemySprite->SetVisible(true);

    m_BattleLogic = std::make_unique<BattleManager>(m_PlayerPokemon, m_EnemyPokemon, false);
    RefreshPanels();

    QueueMessage("Trainer sent out " + m_EnemyPokemon->GetName() + "!");
    StartMessages();
}
