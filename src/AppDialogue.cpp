// App: overworld dialogue and the NPC actions that run when it closes.
#include "App.hpp"
#include "GameFlags.hpp"
#include "ItemDatabase.hpp"
#include "NpcActions.hpp"
#include "PokemonDatabase.hpp"
#include "ResourcePaths.hpp"
#include "Util/Input.hpp"
#include "Util/Keycode.hpp"
#include "Util/Logger.hpp"

// ==========================================
// DIALOGUE BOX
// ==========================================

void App::OpenDialogue(const std::vector<DialogueLine>& lines, std::shared_ptr<NPC> npc) {
    m_ActiveNPC = npc;
    m_CurrentDialogueLines = lines;
    m_CurrentDialogueIndex = 0;
    m_DialogueBoxUI->SetVisible(true);
    m_DialogueUI->SetVisible(true);
    m_CurrentState = State::DIALOGUE;
    if (!m_CurrentDialogueLines.empty()) ShowDialogueLine();
}

void App::ShowDialogue(const std::vector<DialogueLine>& lines) {
    if (lines.empty()) return;
    m_StartMenu->SetVisible(false);
    OpenDialogue(lines, nullptr);   // plain message: no NPC action afterwards
}

void App::SetDialogueText(const std::string& text) {
    m_DialogueText->SetText(text);
    float textHalfWidth = m_DialogueText->GetSize().x / 2.0f;
    m_DialogueUI->m_Transform.translation.x = -600.0f + textHalfWidth;
}

void App::ShowDialogueLine() {
    if (m_CurrentDialogueIndex >= m_CurrentDialogueLines.size()) return;
    DialogueLine& line = m_CurrentDialogueLines[m_CurrentDialogueIndex];
    auto& party = m_Character->GetParty();
    const bool validMember = line.partyIndex >= 0 &&
                             line.partyIndex < static_cast<int>(party.size()) &&
                             party[line.partyIndex];

    switch (line.kind) {
        case DialogueLine::Kind::LearnMove:
            // A party member wants a 5th move: ask which one to forget.
            if (validMember) {
                m_FieldLearn = {};
                m_FieldLearn.active = true;
                m_FieldLearn.target = party[line.partyIndex];
                m_FieldLearn.move   = line.text;
                ShowFieldLearnPrompt();
                return;
            }
            line = DialogueLine("...");
            break;

        case DialogueLine::Kind::Evolve:
            // Evolve now and announce it.
            if (validMember) {
                auto& pkmn = party[line.partyIndex];
                const std::string oldName = pkmn->GetName();
                pkmn->ClearEvolutionCheck();
                if (PokemonDatabase::Evolve(*pkmn)) {
                    line = DialogueLine("What? " + oldName + " is evolving!");
                    m_CurrentDialogueLines.insert(
                        m_CurrentDialogueLines.begin() + m_CurrentDialogueIndex + 1,
                        DialogueLine("Congratulations! Your " + oldName + " evolved into " +
                                     pkmn->GetName() + "!"));
                } else {
                    line = DialogueLine(oldName + " looks happy.");
                }
            } else {
                line = DialogueLine("...");
            }
            break;

        case DialogueLine::Kind::Text:
            break;
    }

    SetDialogueText(m_CurrentDialogueLines[m_CurrentDialogueIndex].text);
}

// ==========================================
// FIELD "FORGET A MOVE?" PROMPT
// ==========================================

void App::ShowFieldLearnPrompt() {
    const auto& p = m_FieldLearn.target;
    if (!m_FieldLearn.choosing) {
        SetDialogueText(p->GetName() + " wants to learn " + m_FieldLearn.move + ",\n"
                        "but it already knows 4 moves.\n"
                        "Forget a move?  [Z] Yes  [X] No");
        return;
    }
    auto moves = p->GetMoves();
    auto cell = [&](int i) {
        std::string name = (i < static_cast<int>(moves.size())) ? moves[i] : "-";
        return std::string(i == m_FieldLearn.cursor ? "> " : "   ") + name;
    };
    SetDialogueText("Forget which move?  [Z] Forget  [X] Cancel\n" +
                    cell(0) + "        " + cell(1) + "\n" +
                    cell(2) + "        " + cell(3));
}

void App::ProcessFieldLearnPrompt() {
    auto& prompt = m_FieldLearn;
    const std::string name = prompt.target->GetName();
    auto finish = [&](const std::string& text) {
        prompt = {};
        m_CurrentDialogueLines[m_CurrentDialogueIndex] = text;   // the result replaces the prompt line
        SetDialogueText(text);
    };

    if (!prompt.choosing) {
        if (Util::Input::IsKeyDown(Util::Keycode::Z)) {
            prompt.choosing = true;
            prompt.cursor = 0;
            ShowFieldLearnPrompt();
        } else if (Util::Input::IsKeyDown(Util::Keycode::X) || Util::Input::IsKeyDown(Util::Keycode::ESCAPE)) {
            finish(name + " did not learn " + prompt.move + ".");
        }
        return;
    }

    const int count = static_cast<int>(prompt.target->GetMoves().size());
    bool moved = false;
    if (Util::Input::IsKeyDown(Util::Keycode::UP) || Util::Input::IsKeyDown(Util::Keycode::DOWN)) {
        prompt.cursor = (prompt.cursor + 2) % 4;
        moved = true;
    } else if (Util::Input::IsKeyDown(Util::Keycode::LEFT) || Util::Input::IsKeyDown(Util::Keycode::RIGHT)) {
        prompt.cursor += (prompt.cursor % 2 == 0) ? 1 : -1;
        moved = true;
    } else if (Util::Input::IsKeyDown(Util::Keycode::Z) && prompt.cursor < count) {
        std::string forgotten = prompt.target->ReplaceMove(prompt.cursor, prompt.move);
        finish("1, 2, and... Poof!\n" + name + " forgot " + forgotten + " and learned " + prompt.move + "!");
        return;
    } else if (Util::Input::IsKeyDown(Util::Keycode::X) || Util::Input::IsKeyDown(Util::Keycode::ESCAPE)) {
        finish(name + " did not learn " + prompt.move + ".");
        return;
    }
    if (moved) ShowFieldLearnPrompt();
}

// ==========================================
// DIALOGUE STATE
// ==========================================

void App::ProcessDialogueState() {
    // Prompts that take all input while they are open
    if (m_PendingStarterConfirm) {
        ProcessStarterConfirm();
        return;
    }
    if (m_FieldLearn.active) {
        ProcessFieldLearnPrompt();
        return;
    }

    if (!Util::Input::IsKeyDown(Util::Keycode::Z)) return;

    // Next line
    if (!m_CurrentDialogueLines.empty() &&
        m_CurrentDialogueIndex < m_CurrentDialogueLines.size() - 1) {
        m_CurrentDialogueIndex++;
        ShowDialogueLine();
        return;
    }

    // Last line: close the box, then run the NPC's action (if any)
    m_DialogueBoxUI->SetVisible(false);
    m_DialogueUI->SetVisible(false);
    m_Map->SetPaused(false);

    // No NPC, or its level was unloaded while the box was open: nothing to run.
    std::shared_ptr<NPC> npc = m_ActiveNPC.lock();
    m_ActiveNPC.reset();
    if (!npc) {
        m_CurrentState = State::UPDATE;
        return;
    }

    const NpcActionRequest request = TakeNpcAction(*npc);
    npc->SetLocked(false);
    RunNpcAction(request);
}

void App::ProcessStarterConfirm() {
    const bool yes = Util::Input::IsKeyDown(Util::Keycode::Z);
    const bool no  = Util::Input::IsKeyDown(Util::Keycode::X) ||
                     Util::Input::IsKeyDown(Util::Keycode::ESCAPE);
    if (!yes && !no) return;

    m_PokemonMenu->Hide();   // the preview overlay
    m_PendingStarterConfirm = false;
    if (yes) {
        m_Character->AddPokemon(m_StarterToGive);
        GameFlags::Set("chosen_starter", true);
        LOG_INFO("Player selected starter: {}", m_StarterToGive->GetName());
        ShowDialogue({"Received " + m_StarterToGive->GetName() + "! Take good care of it!"});
    } else {
        ShowDialogue({"You decided not to choose " + m_StarterToGive->GetName() + "."});
    }
    m_StarterToGive.reset();
}

// ==========================================
// NPC ACTIONS
// ==========================================

App::NpcActionRequest App::TakeNpcAction(NPC& npc) {
    NpcActionRequest r;
    r.action   = npc.GetActionType();
    r.data     = npc.GetActionData();
    r.flag     = npc.GetInteractFlag();
    r.category = npc.GetActionCategory();
    r.party    = npc.GetParty();
    if (r.action == NPCAction::BATTLE) {
        r.rewardItem     = npc.GetRewardItemName();
        r.rewardQty      = npc.GetRewardQuantity();
        r.rewardMoney    = npc.GetRewardMoney();
        r.rewardCategory = npc.GetRewardItemCategory();
    }
    if (r.action == NPCAction::SHOP) r.shopItems = npc.GetShopItems();
    return r;
}

void App::RunNpcAction(const NpcActionRequest& request) {
    m_CurrentState = State::UPDATE;   // handlers that open something change it
    switch (request.action) {
        case NPCAction::HEAL:           HandleHealAction(request); break;
        case NPCAction::SHOP:           HandleShopAction(request); break;
        case NPCAction::GIVE_ITEM:      HandleGiveItemAction(request); break;
        case NPCAction::BATTLE:         HandleBattleAction(request); break;
        case NPCAction::CHECK_ITEM:     HandleCheckItemAction(request); break;
        case NPCAction::WARP:           HandleWarpAction(request); break;
        case NPCAction::SELECT_STARTER: HandleSelectStarterAction(request); break;
        case NPCAction::BUY_POKEMON:    HandleBuyPokemonAction(request); break;
        case NPCAction::NONE:           break;
    }
}

void App::HandleHealAction(const NpcActionRequest& request) {
    NpcActions::HealParty(*m_Character);
    // A white-out brings the player back here.
    m_LastHealMapPath = m_Map->GetCurrentLevelPath();
    m_LastHealX       = m_Character->GetGridX();
    m_LastHealY       = m_Character->GetGridY();
    m_HasHealLocation = true;
    if (!request.flag.empty()) GameFlags::Set(request.flag, true);
}

void App::HandleShopAction(const NpcActionRequest& request) {
    if (request.shopItems.empty()) {
        LOG_WARN("SHOP NPC had no shopItems – shop not opened.");
        return;
    }
    m_CurrentShopData.items = request.shopItems;
    m_CurrentShopData.shopName = "Shop";
    auto getProps = [](const std::string& name) -> const ItemProperties& {
        return ItemDatabase::GetProperties(name);
    };
    m_ShopMenu->LoadBuyItems(m_CurrentShopData.items, getProps);
    m_ShopMenu->Show(ShopMenu::Mode::BUY, m_Character->GetMoney());
    m_CurrentState = State::SHOP;
}

void App::HandleGiveItemAction(const NpcActionRequest& request) {
    if (!request.data.empty()) {
        m_Character->AddItem(request.data, request.category, 1);
        LOG_INFO("Player received: {} (qty: 1)", request.data);
    }
    if (!request.flag.empty()) GameFlags::Set(request.flag, true);
}

void App::HandleBattleAction(const NpcActionRequest& request) {
    // Paid out by ProcessBattleState if the player wins.
    m_PendingRewardItem     = request.rewardItem;
    m_PendingRewardQty      = request.rewardQty;
    m_PendingRewardMoney    = request.rewardMoney;
    m_PendingBattleFlag     = request.flag;
    m_PendingRewardCategory = request.rewardCategory;

    m_Character->SetVisible(false);
    m_Map->SetVisible(false);
    m_BattleUI->StartTrainerBattle(m_Character->GetParty(), request.party, m_PendingBattleFlag);

    // Music for this trainer's flag, else the default battle music
    std::string battleTrack = GetMapBGM(request.flag);
    if (battleTrack == GetMapBGM("DEFAULT")) battleTrack = GetMapBGM("DEFAULT_BATTLE");
    PlayBGM(battleTrack);

    m_CurrentState = State::BATTLE;
}

void App::HandleCheckItemAction(const NpcActionRequest& request) {
    if (!request.data.empty() && m_Character->GetItemCount(request.data) > 0) {
        if (!request.flag.empty()) GameFlags::Set(request.flag, true);
    }
}

void App::HandleWarpAction(const NpcActionRequest& request) {
    if (auto warp = NpcActions::ParseWarp(request.data)) {
        m_Map->LoadLevel(ResourcePaths::Root() + "/maps/" + warp->mapFile);
        m_Map->LoadConnections(ResourcePath("/maps/connections.txt"));
        m_Character->SetGridPosition(warp->x, warp->y);
        m_Map->WarpTo(warp->x, warp->y);
    }
    m_Character->StopMoving();
    m_Character->ClearDoorFlag();
}

void App::HandleSelectStarterAction(const NpcActionRequest& request) {
    if (request.data.empty() || GameFlags::Get("chosen_starter")) return;

    auto preview = NpcActions::CreateStarter(request.data);
    if (!preview) {
        LOG_ERROR("Unknown starter species: {}", request.data);
        return;
    }
    // Show the Pokemon and ask; ProcessStarterConfirm handles the answer.
    m_StarterToGive = preview;
    m_PendingStarterConfirm = true;
    m_PokemonMenu->ShowPreview(*preview);
    OpenDialogue({"Do you want to choose " + preview->GetName() + "? [Z] Yes  [X] No"}, nullptr);
}

void App::HandleBuyPokemonAction(const NpcActionRequest&) {
    const auto feedback = NpcActions::BuyPokemon(*m_Character);
    OpenDialogue(std::vector<DialogueLine>(feedback.begin(), feedback.end()), nullptr);
}
