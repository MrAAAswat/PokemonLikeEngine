#include "BattleUI.hpp"
#include "ResourcePaths.hpp"
#include "Util/Input.hpp"
#include "Util/Keycode.hpp"
#include "Util/Image.hpp"
#include "Util/Renderer.hpp"
#include "Util/Logger.hpp"
#include "PokemonDatabase.hpp"
#include "string"
#include <cmath>   // For std::sin
#include <cstdlib> // For rand()
#include <algorithm> // For std::clamp

const std::string POKEMON_RES = ResourcePaths::Root() + "/Pokemon/";
const std::string BATTLE_RES = ResourcePaths::Root() + "/battle/";
const std::string FONT_PATH = ResourcePaths::Root() + "/Fonts/PokemonClassic.ttf"; 

BattleUI::BattleUI(std::shared_ptr<Util::Renderer> renderer) 
    : m_Renderer(renderer) 
{
    
    // Inside BattleUI::BattleUI(std::shared_ptr<Util::Renderer> renderer)
    m_AnimPlayer = std::make_shared<AnimationPlayer>(m_Renderer, m_SheetCache, 100);
    if (m_AnimPlayer) {
        LOG_INFO("AnimationPlayer successfully initialized in BattleUI.");
    }
    else{
        LOG_INFO("AnimationPlayer unsuccessfully initialized in BattleUI.");

    }
    // ==========================================
    // MASTER SCALE
    // ==========================================
    glm::vec2 battleScale = {3.5f, 3.5f}; 
    m_PokemonMenu = std::make_shared<PokemonMenu>(renderer);
    // ==========================================
    // 1. BACKGROUND & BASES
    // ==========================================
    m_Background = std::make_shared<Util::GameObject>();
    m_Background->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "battle_bg_grass.png"));
    m_Background->m_Transform.scale = {5.0f, 5.0f};
    m_Background->m_Transform.translation = {0.0f, 0.0f}; 
    m_Background->SetZIndex(10); 

    m_PlayerBase = std::make_shared<Util::GameObject>();
    m_PlayerBase->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "player_base_grass.png"));
    m_PlayerBase->m_Transform.scale = battleScale;
    m_PlayerBase->m_Transform.translation = {-250.0f, -120.0f}; 
    m_PlayerBase->SetZIndex(11); 

    m_EnemyBase = std::make_shared<Util::GameObject>();
    m_EnemyBase->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "enemy_base_grass.png"));
    m_EnemyBase->m_Transform.scale = battleScale;
    m_EnemyBase->m_Transform.translation = {400.0f, 80.0f}; 
    m_EnemyBase->SetZIndex(11);

    // ==========================================
    // 2. SPRITES
    // ==========================================
    m_EnemySprite = std::make_shared<Util::GameObject>();
    m_EnemySprite->m_Transform.scale = battleScale;
    m_EnemySprite->m_Transform.translation = {400.0f, 150.0f}; 
    m_EnemySprite->SetZIndex(12);

    m_PlayerSprite = std::make_shared<Util::GameObject>();
    m_PlayerSprite->m_Transform.scale = battleScale;
    m_PlayerSprite->m_Transform.translation = {-270.0f, -50.0f}; 
    m_PlayerSprite->SetZIndex(12);

    // ==========================================
    // 3. PANELS (HP Bars)
    // ==========================================
    m_EnemyPanel = std::make_shared<Util::GameObject>();
    m_EnemyPanel->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "enemy_panel.png"));
    m_EnemyPanel->m_Transform.scale = {5.0f, 4.0f};
    m_EnemyPanel->m_Transform.translation = {-340.0f, 280.0f}; 
    m_EnemyPanel->SetZIndex(13);

    m_PlayerPanel = std::make_shared<Util::GameObject>();
    m_PlayerPanel->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "player_panel.png"));
    m_PlayerPanel->m_Transform.scale = {4.8f, 4.0f};
    m_PlayerPanel->m_Transform.translation = {340.0f, -50.0f}; 
    m_PlayerPanel->SetZIndex(13);

    // --- NEW: DYNAMIC BARS ---
    m_EnemyHPBar = std::make_shared<Util::GameObject>();
    m_EnemyHPBar->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "bar_green.png"));
    m_EnemyHPBar->m_Transform.scale = {6.0f, 4.0f}; // Fixed scale Y
    m_EnemyHPBar->SetZIndex(14); 

    m_PlayerHPBar = std::make_shared<Util::GameObject>();
    m_PlayerHPBar->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "bar_green.png"));
    m_PlayerHPBar->m_Transform.scale = {4.8f, 4.0f}; // Fixed scale Y
    m_PlayerHPBar->SetZIndex(14); 

    m_PlayerEXPBar = std::make_shared<Util::GameObject>();
    m_PlayerEXPBar->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "bar_blue.png"));
    m_PlayerEXPBar->m_Transform.scale = {4.8f, 4.0f}; // Fixed scale Y
    m_PlayerEXPBar->SetZIndex(14); 

    // --- NEW: PLAYER HP NUMBERS ---
    m_PlayerHPText = std::make_shared<Util::Text>(FONT_PATH, 25, "HP: 50/50", Util::Color{0, 0, 0, 255});
    m_PlayerHPTextObj = std::make_shared<Util::GameObject>();
    m_PlayerHPTextObj->SetDrawable(m_PlayerHPText);
    m_PlayerHPTextObj->SetZIndex(14); 

    // ==========================================
    // 4. DIALOGUE & COMMAND MENU
    // ==========================================
    m_DialogueBox = std::make_shared<Util::GameObject>();
    m_DialogueBox->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "dialogue_box.png"));
    m_DialogueBox->m_Transform.scale = {5.33f, 4.0f}; 
    m_DialogueBox->m_Transform.translation = {0.20f, -265.0f}; 
    m_DialogueBox->SetZIndex(14); 

    m_CommandBox = std::make_shared<Util::GameObject>();
    m_CommandBox->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "command_box.png"));
    m_CommandBox->m_Transform.scale = {4.0f, 4.0f}; 
    m_CommandBox->m_Transform.translation = {400.0f, -260.0f}; 
    m_CommandBox->SetZIndex(15); 

    m_MoveBox = std::make_shared<Util::GameObject>();
    m_MoveBox->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "move_box.png")); 
    m_MoveBox->m_Transform.scale = {4.0f, 4.0f}; 
    m_MoveBox->m_Transform.translation = {0.0f, -250.0f}; 
    m_MoveBox->SetZIndex(14); 

    m_MenuCursor = std::make_shared<Util::GameObject>();
    m_MenuCursor->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "cursor.png"));
    m_MenuCursor->m_Transform.scale = {3.5f, 3.5f}; ;
    m_MenuCursor->m_Transform.translation = {170.0f, -200.0f}; 
    m_MenuCursor->SetZIndex(16); 

    m_DialogueText = std::make_shared<Util::Text>(FONT_PATH, 20, "What will you do?", Util::Color{255, 255, 255, 255});
    
    m_DialogueTextObj = std::make_shared<Util::GameObject>();
    m_DialogueTextObj->SetDrawable(m_DialogueText);
    m_DialogueTextObj->SetZIndex(100); 
    m_DialogueTextObj->m_Transform.translation = {-460.0f, -120.0f}; 
        // levels

    // --- ENEMY LEVEL TEXT ---
    //m_EnemyLevelText = std::make_shared<Util::GameObject>();
    m_EnemyLevelTextDrawable = std::make_shared<Util::Text>(
    FONT_PATH, 26, "Lv99", Util::Color::FromName(Util::Colors::BLACK));
    
    // 2. Assign it to the GameObject
    m_EnemyLevelText = std::make_shared<Util::GameObject>();
    m_EnemyLevelText->SetDrawable(m_EnemyLevelTextDrawable);
    
    m_EnemyLevelText->SetZIndex(16);
    m_EnemyLevelText->m_Transform.translation = {-195.0f, 295.0f}; 
    


    // --- PLAYER LEVEL TEXT ---
    //m_PlayerLevelText = std::make_shared<Util::GameObject>();    
    m_PlayerLevelTextDrawable = std::make_shared<Util::Text>(
    FONT_PATH, 26, "Lv99", Util::Color::FromName(Util::Colors::BLACK));
    
    // 2. Assign it to the GameObject
    m_PlayerLevelText = std::make_shared<Util::GameObject>();
    m_PlayerLevelText->SetDrawable(m_PlayerLevelTextDrawable);
    
    m_PlayerLevelText->SetZIndex(16);
    m_PlayerLevelText->m_Transform.translation = {582.0f, -13.0f}; 
    m_PokeballAnimator = std::make_shared<PokeballAnimator>(m_Renderer);
    
    m_Renderer->AddChild(m_EnemyLevelText);
    m_Renderer->AddChild(m_PlayerLevelText);
    // ADD MAIN GAMEOBJECTS TO RENDERER
    m_Renderer->AddChild(m_MoveBox);
    m_Renderer->AddChild(m_DialogueTextObj);
    m_Renderer->AddChild(m_Background);
    m_Renderer->AddChild(m_PlayerBase);
    m_Renderer->AddChild(m_EnemyBase);
    m_Renderer->AddChild(m_EnemySprite);
    m_Renderer->AddChild(m_PlayerSprite);
    m_Renderer->AddChild(m_EnemyPanel);
    m_Renderer->AddChild(m_PlayerPanel);
    
    // ADD THE NEW BARS AND HP TEXT
    m_Renderer->AddChild(m_EnemyHPBar);
    m_Renderer->AddChild(m_PlayerHPBar);
    m_Renderer->AddChild(m_PlayerEXPBar);
    m_Renderer->AddChild(m_PlayerHPTextObj);

    m_Renderer->AddChild(m_DialogueBox);
    m_Renderer->AddChild(m_CommandBox);
    m_Renderer->AddChild(m_MenuCursor);

    m_Animator = std::make_unique<BattleAnimator>(m_PlayerSprite, m_EnemySprite, m_Renderer);
// Pass the renderer, our new asset store, and a Z-index of 100
    //m_AnimPlayer = std::make_shared<AnimationPlayer>(renderer, m_AnimAssets, 100);

    // ==========================================
    // 5. MOVE TEXTS
    // ==========================================
    for (int i = 0; i < 4; i++) {
        m_MoveTexts[i] = std::make_shared<Util::Text>(FONT_PATH, 20, "-", Util::Color{0, 0, 0, 255});
        
        m_MoveTextObjs[i] = std::make_shared<Util::GameObject>();
        m_MoveTextObjs[i]->SetDrawable(m_MoveTexts[i]);
        m_MoveTextObjs[i]->SetZIndex(100); 
        
        float startX = -310.0f; 
        float startY = -220.0f; 
        float xOffset = (i % 2 == 1) ? 300.0f : 0.0f; 
        float yOffset = (i >= 2) ? -65.0f : 0.0f; 
        
        m_MoveTextObjs[i]->m_Transform.translation = {startX + xOffset, startY + yOffset};
        m_Renderer->AddChild(m_MoveTextObjs[i]);
    }

    // PP and type of the highlighted move, drawn into the right-hand panel
    // of move_box.png ("PP   /" and "TYPE/").
    m_PPText = std::make_shared<Util::Text>(FONT_PATH, 20, "-", Util::Color{0, 0, 0, 255});
    m_PPTextObj = std::make_shared<Util::GameObject>();
    m_PPTextObj->SetDrawable(m_PPText);
    m_PPTextObj->SetZIndex(100);
    m_Renderer->AddChild(m_PPTextObj);

    m_MoveTypeText = std::make_shared<Util::Text>(FONT_PATH, 18, "-", Util::Color{0, 0, 0, 255});
    m_MoveTypeTextObj = std::make_shared<Util::GameObject>();
    m_MoveTypeTextObj->SetDrawable(m_MoveTypeText);
    m_MoveTypeTextObj->SetZIndex(100);
    m_Renderer->AddChild(m_MoveTypeTextObj);

    // Pokemon names (with status badge) in the empty name area of each panel
    m_PlayerNameText = std::make_shared<Util::Text>(FONT_PATH, 20, "-", Util::Color{0, 0, 0, 255});
    m_PlayerNameObj = std::make_shared<Util::GameObject>();
    m_PlayerNameObj->SetDrawable(m_PlayerNameText);
    m_PlayerNameObj->SetZIndex(16);
    m_Renderer->AddChild(m_PlayerNameObj);

    m_EnemyNameText = std::make_shared<Util::Text>(FONT_PATH, 20, "-", Util::Color{0, 0, 0, 255});
    m_EnemyNameObj = std::make_shared<Util::GameObject>();
    m_EnemyNameObj->SetDrawable(m_EnemyNameText);
    m_EnemyNameObj->SetZIndex(16);
    m_Renderer->AddChild(m_EnemyNameObj);

    
    
    Hide();
}

void BattleUI::Show(std::vector<std::shared_ptr<Pokemon>> playerParty,
                    std::shared_ptr<Pokemon> wildPokemon,
                    const std::string& battleFlag) {
    BeginBattle(playerParty, wildPokemon, battleFlag, false);
}

void BattleUI::BeginBattle(std::vector<std::shared_ptr<Pokemon>> playerParty,
                           std::shared_ptr<Pokemon> wildPokemon,
                           const std::string& battleFlag, bool isTrainerBattle) {
    m_BattleFlag = battleFlag;
    m_IsTrainerBattle   = isTrainerBattle;
    m_AwaitingAck       = false;
    m_EvolutionChecked  = false;
    m_LearnMoveChoosing = false;
    m_PendingLearnMove.clear();
    m_LearnMoveTarget.reset();
    while (!m_DialogueQueue.empty()) m_DialogueQueue.pop();
    
    m_Animator->ResetState(BattleSide::PLAYER);
    m_Animator->ResetState(BattleSide::ENEMY);
    m_Animator->AnimateHPDrain(BattleSide::PLAYER, m_DisplayPlayerHPPercent, m_DisplayPlayerHPPercent);

    // --- CRASH PREVENTION ---
    if (playerParty.empty() || !playerParty[0]) {
        LOG_ERROR("CRASH PREVENTED: Player party is empty or null!");
        return;
    }
    if (!wildPokemon) {
        LOG_ERROR("CRASH PREVENTED: Enemy Pokemon is null!");
        return;
    }

    //m_TargetPlayerHP = m_PlayerPokemon->GetCurrentHP();
    //m_TargetEnemyHP = m_EnemyPokemon->GetCurrentHP();

    m_BattleOver = false;
    m_EnemySprite->m_Transform.translation.y = 150.0f;  // Snap enemy to base height
    m_PlayerSprite->m_Transform.translation.y = -30.0f;
    m_UIState = UIState::ANIMATING;
    m_IsVisible = true;
    
    // --- FIND FIRST ALIVE POKEMON ---
    std::shared_ptr<Pokemon> startingPokemon = playerParty[0]; 
    for (auto p : playerParty) {
        if (p && p->GetCurrentHP() > 0) {
            startingPokemon = p;
            break;
        }
    }
    
    m_BattleLogic = std::make_unique<BattleManager>(startingPokemon, wildPokemon, !isTrainerBattle);
    m_MoveBox->SetVisible(false);
    
    // --- CACHE POKEMON FOR UI UPDATES ---
    m_PlayerPokemon = startingPokemon;
    m_EnemyPokemon = wildPokemon;
    
    // ADD THESE LINES HERE to fix the HP bars draining to 0
    m_TargetPlayerHP = m_PlayerPokemon->GetCurrentHP();
    m_TargetEnemyHP = m_EnemyPokemon->GetCurrentHP();
    m_EscapeSuccessful = false;

    SetDialogue("What will you do?"); 
    
    std::string enemyName = wildPokemon->GetName();
    std::transform(enemyName.begin(), enemyName.end(), enemyName.begin(), ::tolower);
    
    std::string playerName = startingPokemon->GetName();
    std::transform(playerName.begin(), playerName.end(), playerName.begin(), ::tolower);

    m_EnemyFrame1 = ResourceManager::GetImageStore().Get(POKEMON_RES + enemyName + "_front_1.png");
    m_EnemyFrame2 = ResourceManager::GetImageStore().Get(POKEMON_RES + enemyName + "_front_2.png");

    m_PlayerFrame1 = ResourceManager::GetImageStore().Get(POKEMON_RES + playerName + "_back_1.png");
    m_PlayerFrame2 = ResourceManager::GetImageStore().Get(POKEMON_RES + playerName + "_back_2.png");


   


    m_EnemySprite->SetDrawable(m_EnemyFrame1);
    m_PlayerSprite->SetDrawable(m_PlayerFrame1);

    m_PlayerSprite->m_Transform.translation.x = -870.0f;
    m_EnemyBase->m_Transform.translation.x = 1000.0f;
    m_EnemySprite->m_Transform.translation.x = 1000.0f;

    m_SlideTimer = 0;
    m_IsSlidingIn = true;
    m_IsIntroAnimating = false;
    m_IntroAnimTimer = 0;

    m_Background->SetVisible(true);
    m_PlayerBase->SetVisible(true);
    m_EnemyBase->SetVisible(true);
    m_EnemySprite->SetVisible(true);
    m_PlayerSprite->SetVisible(true);

    m_EnemyPanel->SetVisible(false);
    m_PlayerPanel->SetVisible(false);
    
    // Hide the dynamic UI elements during the intro sliding
    m_EnemyHPBar->SetVisible(false);
    m_PlayerHPBar->SetVisible(false);
    m_PlayerEXPBar->SetVisible(false);
    m_PlayerHPTextObj->SetVisible(false);

    m_DialogueBox->SetVisible(true);
    m_CommandBox->SetVisible(false);
    m_MenuCursor->SetVisible(false);
    m_DialogueTextObj->SetVisible(true); 

    LOG_TRACE("Battle started against {}!", wildPokemon->GetName());

    // Get the levels from the Pokemon objects
    int playerLevel = m_PlayerPokemon->GetLevel();
    int enemyLevel = m_EnemyPokemon->GetLevel();

    // Update the Util::Text components with the new strings
    m_PlayerLevelTextDrawable->SetText(std::to_string(playerLevel));
    m_EnemyLevelTextDrawable->SetText(std::to_string(enemyLevel));
    m_PlayerLevelText->SetVisible(false);
    m_EnemyLevelText->SetVisible(false);
    
    RefreshMoveTexts();
    RefreshPanels();
    m_PlayerNameObj->SetVisible(false);
    m_EnemyNameObj->SetVisible(false);
    m_DisplayPlayerHPPercent = (float)m_PlayerPokemon->GetCurrentHP() / m_PlayerPokemon->GetMaxHP();
    m_DisplayEnemyHPPercent = (float)m_EnemyPokemon->GetCurrentHP() / m_EnemyPokemon->GetMaxHP();
    
    // --- NEW: SNAP THE ANIMATOR TO THE TRUE STARTING HP ---
    m_Animator->AnimateHPDrain(BattleSide::PLAYER, m_DisplayPlayerHPPercent, m_DisplayPlayerHPPercent);
    m_Animator->AnimateHPDrain(BattleSide::ENEMY, m_DisplayEnemyHPPercent, m_DisplayEnemyHPPercent);
    
    if (m_PlayerPokemon->GetExpToNextLevel() > 0) {
        m_DisplayPlayerEXPPercent = (float)m_PlayerPokemon->GetCurrentExp() / m_PlayerPokemon->GetExpToNextLevel();
    } else {
        m_DisplayPlayerEXPPercent = 0.0f;
    }
}

// ============================================================================
// BattleUI::Update() — Patched
//
// Changes from original:
//   [Bug 1 FIX] Removed the direct `m_AnimPlayer->Update(16.6f)` block.
//               BattleAnimator now owns the only AnimationPlayer and its clock.
//
//   [Bug 2 FIX] PlayAttackEffect() now receives a lambda that sets
//               m_IsMoveAnimating = false when the last animation frame fires.
//               This was the freeze/deadlock: the flag was set to true but
//               never reset, permanently blocking WAITING_TEXT progression.
//
//   [No other logic changed] All state machine branches, queue handling,
//               HP/EXP bar updates, and input handling are identical to the
//               original. Only the two targeted lines are touched.
// ============================================================================

bool BattleUI::Update() {
    if (!m_IsVisible) return false;

    // ==========================================
    // 1. UPDATE ANIMATOR
    // ==========================================
    if (!m_IsSlidingIn && !m_IsIntroAnimating) {
        m_Animator->Update(16.6f);
    }

    // ==========================================
    // 2. DYNAMIC UI UPDATES (SMOOTH BARS)
    // ==========================================
    float targetEXPPercent = m_DisplayPlayerEXPPercent;

    if (m_PlayerPokemon && m_EnemyPokemon) {
        if (m_AllowEXPAnimation && m_PlayerPokemon->GetExpToNextLevel() > 0) {
            targetEXPPercent = (float)m_PlayerPokemon->GetCurrentExp() / m_PlayerPokemon->GetExpToNextLevel();
            targetEXPPercent = std::clamp(targetEXPPercent, 0.0f, 1.0f);
        }
    }

    if (m_PlayerPokemon && m_EnemyPokemon && !m_IsSlidingIn) {
        float animSpeed = 0.01f;

        if (targetEXPPercent < m_DisplayPlayerEXPPercent &&
            targetEXPPercent < 0.5f && m_DisplayPlayerEXPPercent > 0.5f) {
            m_DisplayPlayerEXPPercent = 0.0f;
        }
        if (m_DisplayPlayerEXPPercent < targetEXPPercent) m_DisplayPlayerEXPPercent += animSpeed;
        if (std::abs(m_DisplayPlayerEXPPercent - targetEXPPercent) < animSpeed)
            m_DisplayPlayerEXPPercent = targetEXPPercent;
        m_DisplayPlayerEXPPercent = std::clamp(m_DisplayPlayerEXPPercent, 0.0f, 1.0f);

        m_DisplayPlayerHPPercent = m_Animator->GetPlayerHPPercent();
        m_DisplayEnemyHPPercent  = m_Animator->GetEnemyHPPercent();

        int displayHP = std::round(m_DisplayPlayerHPPercent * m_PlayerPokemon->GetMaxHP());
        std::string hpStr = std::to_string(displayHP) + " / " + std::to_string(m_PlayerPokemon->GetMaxHP());
        m_PlayerHPText->SetText(hpStr);

        float hpTextLeftX = 350.0f, hpTextTopY = -70.0f;
        glm::vec2 hpTextSize = m_PlayerHPText->GetSize();
        m_PlayerHPTextObj->m_Transform.translation.x = hpTextLeftX + (hpTextSize.x / 2.0f);
        m_PlayerHPTextObj->m_Transform.translation.y = hpTextTopY  - (hpTextSize.y / 2.0f);

        UpdateBar(m_EnemyHPBar,   m_DisplayEnemyHPPercent,   -405.0f, 248.0f,  5.1f, true);
        UpdateBar(m_PlayerHPBar,  m_DisplayPlayerHPPercent,   375.0f, -60.0f,  5.0f, true);
        UpdateBar(m_PlayerEXPBar, m_DisplayPlayerEXPPercent,  145.0f, -128.0f, 2.0f, false);
    }

    // ==========================================
    // STATE 1: INTRO ANIMATION
    // ==========================================
    if (m_UIState == UIState::ANIMATING) {
        if (m_IsSlidingIn) {
            m_SlideTimer++;
            m_PlayerSprite->m_Transform.translation.x += 15.0f;
            m_EnemyBase->m_Transform.translation.x   -= 15.0f;
            m_EnemySprite->m_Transform.translation.x -= 15.0f;

            if (m_SlideTimer >= 40) {
                m_IsSlidingIn = false;
                m_EnemyPanel->SetVisible(true);
                m_PlayerPanel->SetVisible(true);
                m_EnemyHPBar->SetVisible(true);
                m_PlayerHPBar->SetVisible(true);
                m_PlayerEXPBar->SetVisible(true);
                m_PlayerHPTextObj->SetVisible(true);
                m_DialogueTextObj->SetVisible(true);
                m_PlayerLevelText->SetVisible(true);
                m_EnemyLevelText->SetVisible(true);
                m_PlayerNameObj->SetVisible(true);
                m_EnemyNameObj->SetVisible(true);
                m_IsIntroAnimating = true;
            }
        }
        else if (m_IsIntroAnimating) {
            m_IntroAnimTimer++;
            if (m_IntroAnimTimer == 30) {
                m_EnemySprite->SetDrawable(m_EnemyFrame2);
                m_PlayerSprite->SetDrawable(m_PlayerFrame2);
            }
            else if (m_IntroAnimTimer == 60) {
                m_EnemySprite->SetDrawable(m_EnemyFrame1);
                m_PlayerSprite->SetDrawable(m_PlayerFrame1);
                m_IsIntroAnimating = false;
                m_UIState     = UIState::MAIN_MENU;
                m_CursorIndex = 0;
                UpdateCursorPosition();
            }
        }
    }
    // ==========================================
    // STATE 2: MAIN COMMAND MENU
    // ==========================================
    else if (m_UIState == UIState::MAIN_MENU) {
        if (Util::Input::IsKeyDown(Util::Keycode::UP) || Util::Input::IsKeyDown(Util::Keycode::DOWN)) {
            m_CursorIndex = (m_CursorIndex + 2) % 4;
            UpdateCursorPosition();
        }
        else if (Util::Input::IsKeyDown(Util::Keycode::LEFT) || Util::Input::IsKeyDown(Util::Keycode::RIGHT)) {
            if (m_CursorIndex % 2 == 0) m_CursorIndex++; else m_CursorIndex--;
            UpdateCursorPosition();
        }

        if (Util::Input::IsKeyDown(Util::Keycode::Z)) {
            if (m_CursorIndex == 0) {
                if (!m_PlayerPokemon->HasUsableMove()) {
                    RunPlayerMove(-1);   // no PP anywhere: Struggle
                    return true;
                }
                m_UIState     = UIState::MOVE_MENU;
                m_CursorIndex = 0;
                RefreshMoveTexts();
                UpdateCursorPosition();
                UpdateMoveInfo();
            }
            else if (m_CursorIndex == 1) {
                if (!m_Player || !m_InventoryMenu) return false;
                m_UIState = UIState::BAG_MENU;
                auto rawInv = m_Player->GetInventory();
                std::map<ItemCategory, std::vector<std::pair<std::string, int>>> categorized;
                for (const auto& [name, data] : rawInv)
                    if (data.quantity > 0)
                        categorized[data.category].push_back({name, data.quantity});
                m_InventoryMenu->Show(categorized, ItemDatabase::GetProperties);
                m_CursorIndex = 0;
                UpdateCursorPosition();
            }
            else if (m_CursorIndex == 2) {
                m_UIState = UIState::POKEMON_MENU;
                m_PokemonMenu->Show(m_Player->GetParty());
            }
            else if (m_CursorIndex == 3) {
                while (!m_DialogueQueue.empty()) m_DialogueQueue.pop();

                // BattleManager decides; a failed escape includes the enemy's move.
                BattleManager::TurnResult result = m_BattleLogic->TryEscape();
                std::stringstream ss(result.message);
                std::string line;
                while (std::getline(ss, line, '\n'))
                    if (!line.empty()) m_DialogueQueue.push(line);
                m_EscapeSuccessful = m_BattleLogic->GetState() ==
                                     BattleManager::BattleState::BATTLE_ESCAPED;
                m_UIState       = UIState::WAITING_TEXT;
                m_TextWaitTimer = 15;
                ProcessNextMessage();
            }
        }
    }
    // ==========================================
    // STATE 3: MOVE SELECTION MENU
    // ==========================================
    else if (m_UIState == UIState::MOVE_MENU) {
        if (Util::Input::IsKeyDown(Util::Keycode::UP) || Util::Input::IsKeyDown(Util::Keycode::DOWN)) {
            m_CursorIndex = (m_CursorIndex + 2) % 4;
            UpdateCursorPosition();
        }
        else if (Util::Input::IsKeyDown(Util::Keycode::LEFT) || Util::Input::IsKeyDown(Util::Keycode::RIGHT)) {
            if (m_CursorIndex % 2 == 0) m_CursorIndex++; else m_CursorIndex--;
            UpdateCursorPosition();
        }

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
    }
    // ==========================================
    // STATE 4: WAITING TEXT
    // ==========================================
    else if (m_UIState == UIState::WAITING_TEXT) {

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

        // ── Empty queue — check win/loss ───────────────────────────────────
        if (m_DialogueQueue.empty()) {
            if (m_Animator->IsBusy()) return true;

            // Let the player read the last line before moving on.
            if (m_AwaitingAck) {
                if (m_TextWaitTimer > 0) { m_TextWaitTimer--; return true; }
                if (!Util::Input::IsKeyDown(Util::Keycode::Z)) return true;
                m_AwaitingAck = false;
            }

            auto state = m_BattleLogic->GetState();

            // Bulletproof HP override
            if (m_EnemyPokemon->GetCurrentHP() <= 0)
                state = BattleManager::BattleState::BATTLE_WON;
            else if (m_PlayerPokemon->GetCurrentHP() <= 0)
                state = BattleManager::BattleState::BATTLE_LOST;

            if (state == BattleManager::BattleState::BATTLE_WON) {
                if (m_IsTrainerBattle) {
                    m_CurrentEnemyIndex++;
                    if (m_CurrentEnemyIndex < static_cast<int>(m_EnemyTeam.size())) {
                        // Next trainer Pokémon — not a full victory yet
                        m_EnemyPokemon = m_EnemyTeam[m_CurrentEnemyIndex];

                        m_Animator->ResetState(BattleSide::ENEMY);
                        m_Animator->AnimateHPDrain(BattleSide::ENEMY, 1.0f, 1.0f, 1.0f);

                        std::string enemyName = m_EnemyPokemon->GetName();
                        std::transform(enemyName.begin(), enemyName.end(), enemyName.begin(), ::tolower);
                        m_EnemyFrame1 = ResourceManager::GetImageStore().Get(POKEMON_RES + enemyName + "_front_1.png");
                        m_EnemyFrame2 = ResourceManager::GetImageStore().Get(POKEMON_RES + enemyName + "_front_2.png");
                        m_EnemySprite->SetDrawable(m_EnemyFrame1);
                        m_EnemySprite->SetVisible(true);

                        m_BattleLogic = std::make_unique<BattleManager>(m_PlayerPokemon, m_EnemyPokemon, false);
                        RefreshPanels();

                        m_DialogueQueue.push("Trainer sent out " + m_EnemyPokemon->GetName() + "!");
                        m_UIState       = UIState::WAITING_TEXT;
                        m_TextWaitTimer = 15;
                        ProcessNextMessage();
                        return true;
                    }
                }

                // ── Evolutions happen once the battle is won ─────────────
                if (!m_EvolutionChecked) {
                    m_EvolutionChecked = true;
                    if (QueueEvolutions()) {
                        m_UIState       = UIState::WAITING_TEXT;
                        m_TextWaitTimer = 15;
                        ProcessNextMessage();
                        return true;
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
                return true;
            }
            else if (state == BattleManager::BattleState::BATTLE_LOST) {
                bool hasSurvivor = false;
                for (auto& p : m_Player->GetParty())
                    if (p->GetCurrentHP() > 0) { hasSurvivor = true; break; }

                if (hasSurvivor) {
                    // Force a switch — not a full loss yet
                    m_UIState = UIState::POKEMON_MENU;
                    m_PokemonMenu->Show(m_Player->GetParty());
                    return true;
                }

                // ── Loss: no Pokémon remaining ─────────────────────────────
                m_PlayerWon  = false;
                m_PlayerLost = true;
                m_BattleOver = true;
                m_IsTrainerBattle = false;
                Hide();
                return true;
            }
            else {
                // Normal turn end — back to main menu
                SetDialogue("What will you do?");
                m_UIState     = UIState::MAIN_MENU;
                m_CursorIndex = 0;
                UpdateCursorPosition();
                return true;
            }
        }

        // ── Process next queued line ───────────────────────────────────────
        std::string nextLine = m_DialogueQueue.front();

        // Level-up: update level, name panel and the HP bar for the new max HP
        if (nextLine.rfind("[LEVEL_UP]", 0) == 0 || nextLine.rfind("[REFRESH_PLAYER]", 0) == 0) {
            m_DialogueQueue.pop();
            if (nextLine.rfind("[REFRESH_PLAYER]", 0) == 0) RefreshPlayerSprite();
            RefreshPanels();
            float pct = (float)m_PlayerPokemon->GetCurrentHP() / std::max(1, m_PlayerPokemon->GetMaxHP());
            m_Animator->AnimateHPDrain(BattleSide::PLAYER, pct, pct);
            return true;
        }
        // New move but four already known: ask which one to forget
        if (nextLine.rfind("[LEARN_MOVE]", 0) == 0) {
            // Wait for Z on the previous line first, like a normal message.
            if (m_Animator->IsBusy() || m_IsMoveAnimating || m_TextWaitTimer > 0) {
                if (m_TextWaitTimer > 0) m_TextWaitTimer--;
                return true;
            }
            if (!Util::Input::IsKeyDown(Util::Keycode::Z)) return true;
            m_DialogueQueue.pop();
            // "[LEARN_MOVE]<move>" for the active Pokemon,
            // "[LEARN_MOVE]<partyIndex>|<move>" for a benched one.
            std::string payload = nextLine.substr(std::string("[LEARN_MOVE]").size());
            m_LearnMoveTarget.reset();
            size_t bar = payload.find('|');
            if (bar != std::string::npos) {
                int idx = std::atoi(payload.substr(0, bar).c_str());
                auto& party = m_Player->GetParty();
                if (idx >= 0 && idx < static_cast<int>(party.size())) m_LearnMoveTarget = party[idx];
                payload = payload.substr(bar + 1);
            }
            m_PendingLearnMove  = payload;
            m_LearnMoveChoosing = false;
            SetDialogue(MoveBoxPokemon()->GetName() + " wants to learn " + m_PendingLearnMove + ",\n"
                        "but it already knows 4 moves.\n"
                        "Forget a move?  [Z] Yes  [X] No");
            m_UIState       = UIState::LEARN_MOVE;
            m_TextWaitTimer = 10;
            return true;
        }
        // Animation tags
        if (nextLine.find("[ANIM:") != std::string::npos) {
            m_DialogueQueue.pop();
            size_t first = nextLine.find(':'), last = nextLine.rfind(':'), end = nextLine.find(']');
            if (first != std::string::npos && last != first) {
                std::string animName  = nextLine.substr(first + 1, last - first - 1);
                std::string targetStr = nextLine.substr(last + 1, end - last - 1);

                if (targetStr == "TARGET_PLAYER" && animName.rfind("Move:", 0) == 0)
                    animName = "OppMove:" + animName.substr(5);

                const BattleAnimDef* animDef = AnimationLibrary::Get().Find(animName);
                if (animDef) {
                    m_IsMoveAnimating = true;
                    BattleSide side = (targetStr == "TARGET_ENEMY") ? BattleSide::ENEMY : BattleSide::PLAYER;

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
            }
            return true;
        }
        // HP sync tags
        else if (nextLine.find("[SYNC_") != std::string::npos) {
            m_DialogueQueue.pop();
            bool   isEnemy    = (nextLine.find("ENEMY") != std::string::npos);
            size_t bracketEnd = nextLine.find(']');
            float  targetHP   = std::stof(nextLine.substr(bracketEnd + 1));

            if (isEnemy) {
                float pct = targetHP / m_EnemyPokemon->GetMaxHP();
                m_Animator->AnimateHPDrain(BattleSide::ENEMY, m_DisplayEnemyHPPercent, pct);
                if (targetHP <= 0) m_Animator->PlayFaint(BattleSide::ENEMY);
            } else {
                float pct = targetHP / m_PlayerPokemon->GetMaxHP();
                m_Animator->AnimateHPDrain(BattleSide::PLAYER, m_DisplayPlayerHPPercent, pct);
                if (targetHP <= 0) m_Animator->PlayFaint(BattleSide::PLAYER);
            }
            return true;
        }

        // Wait for animations / timer, then wait for Z
        if (m_Animator->IsBusy() || m_IsMoveAnimating || m_TextWaitTimer > 0) {
            if (m_TextWaitTimer > 0) m_TextWaitTimer--;
            return true;
        }

        if (Util::Input::IsKeyDown(Util::Keycode::Z)) {
            m_TextWaitTimer = 10;
            ProcessNextMessage();
        }
    }
    // ==========================================
    // STATE 5: BAG MENU
    // ==========================================
else if (m_UIState == UIState::BAG_MENU) {
    // Navigation/close runs first, but we block Z from reaching it
    if (!Util::Input::IsKeyDown(Util::Keycode::Z)) {
        if (m_InventoryMenu->Update()) {
            m_InventoryMenu->Hide();
            m_UIState = UIState::MAIN_MENU;
            m_CursorIndex = 1;
            UpdateCursorPosition();
            return true;
        }
    }

    // Z is handled exclusively here — never leaks into InventoryMenu::Update()
    if (Util::Input::IsKeyDown(Util::Keycode::Z)) {
        std::string selectedItem = m_InventoryMenu->GetSelectedItem();
        LOG_INFO("[BAG_MENU] Z pressed, selected: '{}'", selectedItem);

        // Eat the input regardless, so the menu can't also react to it
        if (selectedItem.empty() || !IsUsableInBattle(selectedItem)) {
            return true;
        }

        bool isPokeball = ItemDatabase::IsBall(selectedItem);
        m_InventoryMenu->Hide();

        // Trainers' Pokemon can't be caught: refuse before the ball is used up
        // or the throw animation starts.
        if (isPokeball && !m_BattleLogic->IsWildBattle()) {
            while (!m_DialogueQueue.empty()) m_DialogueQueue.pop();
            m_DialogueQueue.push("The trainer blocked the ball!");
            m_DialogueQueue.push("You can't catch a trainer's Pokemon!");
            m_UIState = UIState::WAITING_TEXT;
            m_TextWaitTimer = 15;
            ProcessNextMessage();
            return true;
        }

        if (isPokeball) {
            m_PendingBall = selectedItem;
            while (!m_DialogueQueue.empty()) m_DialogueQueue.pop();
            m_BattleLogic->UseItem(m_Player, m_EnemyPokemon, selectedItem);
            m_Player->RemoveItem(selectedItem, 1);
            bool caught = (m_BattleLogic->GetState() == BattleManager::BattleState::BATTLE_WON);

            if (caught) {
                //m_Player->AddPokemon(m_EnemyPokemon);
                m_PokeballAnimator->StartCatch({-270.0f, -50.0f}, {400.0f, 150.0f}, true, m_EnemySprite, selectedItem);
                m_UIState = UIState::CATCH_ANIMATION;
            } else {
                m_PokeballAnimator->StartCatch({-270.0f, -50.0f}, {400.0f, 150.0f}, false, m_EnemySprite, selectedItem);
                m_UIState = UIState::CATCH_ANIMATION;
            }
        } else {
            m_PendingItem = selectedItem;
            m_IsTargetingForItem = true;
            m_PokemonMenu->Show(m_Player->GetParty());
            m_UIState = UIState::POKEMON_MENU;
        }
        return true;
    }
}
    // ==========================================
    // STATE 6: POKEMON MENU
    // ==========================================
    else if (m_UIState == UIState::POKEMON_MENU) {
        bool menuDone = m_PokemonMenu->Update();

        if (menuDone) {
            if (m_PokemonMenu->WasActionSelected()) {
                // Z was pressed — handle selection
                int selectedIdx = m_PokemonMenu->GetSelectedIndex();
                auto party = m_Player->GetParty();
                if (selectedIdx < 0 || selectedIdx >= static_cast<int>(party.size())) return true;
                auto selectedPokemon = party[selectedIdx];
                if (!selectedPokemon) return true;

                if (m_IsTargetingForItem) {
                    if (selectedPokemon->IsFainted()) {
                        m_PokemonMenu->Hide();
                        while (!m_DialogueQueue.empty()) m_DialogueQueue.pop();
                        m_DialogueQueue.push(selectedPokemon->GetName() + " is fainted!");
                        m_IsTargetingForItem = false;
                        m_PendingItem.clear();
                        m_UIState = UIState::WAITING_TEXT;
                        m_TextWaitTimer = 15;
                        ProcessNextMessage();
                        return true;
                    }

                    m_PokemonMenu->Hide();
                    while (!m_DialogueQueue.empty()) m_DialogueQueue.pop();
                    m_BattleLogic->UseItem(m_Player, selectedPokemon, m_PendingItem);

                    // Using an item takes the turn, so the enemy acts (only if it worked)
                    if (m_BattleLogic->GetState() == BattleManager::BattleState::EXECUTING_ENEMY_TURN) {
                        m_BattleLogic->SetState(BattleManager::BattleState::SELECTING_ACTION);
                        BattleManager::TurnResult enemyResult = m_BattleLogic->ExecuteEnemyMove();
                        std::stringstream ss(enemyResult.message);
                        std::string line;
                        while (std::getline(ss, line, '\n'))
                            if (!line.empty()) m_BattleLogic->m_MessageQueue.push(line);
                    }

                    auto& msgQueue = m_BattleLogic->m_MessageQueue;
                    while (!msgQueue.empty()) {
                        m_DialogueQueue.push(msgQueue.front());
                        msgQueue.pop();
                    }
                    if (m_DialogueQueue.empty())
                        m_DialogueQueue.push("Used " + m_PendingItem + "!");

                    m_IsTargetingForItem = false;
                    m_PendingItem.clear();
                    m_UIState = UIState::WAITING_TEXT;
                    m_TextWaitTimer = 15;
                    ProcessNextMessage();
                    return true;
                }

                // Normal switch
                if (selectedPokemon->GetCurrentHP() <= 0) return true;
                if (selectedPokemon == m_PlayerPokemon) return true;

                m_PokemonMenu->Hide();
                while (!m_DialogueQueue.empty()) m_DialogueQueue.pop();
                bool wasFainted = (m_PlayerPokemon->GetCurrentHP() <= 0);
                if (!wasFainted) m_DialogueQueue.push("Come back, " + m_PlayerPokemon->GetName() + "!");
                m_DialogueQueue.push("Go! " + selectedPokemon->GetName() + "!");

                m_PlayerPokemon = selectedPokemon;
                m_BattleLogic->SetPlayerPokemon(m_PlayerPokemon);

                RefreshPlayerSprite();
                m_PlayerSprite->SetVisible(true);
                RefreshPanels();

                float startPct = (float)m_PlayerPokemon->GetCurrentHP() / m_PlayerPokemon->GetMaxHP();
                m_Animator->ResetState(BattleSide::PLAYER);
                m_Animator->AnimateHPDrain(BattleSide::PLAYER, startPct, startPct);

                if (!wasFainted) {
                    // The enemy's move message already carries its animation tag.
                    BattleManager::TurnResult enemyResult = m_BattleLogic->ExecuteEnemyMove();
                    std::stringstream ss(enemyResult.message);
                    std::string line;
                    while (std::getline(ss, line, '\n'))
                        if (!line.empty()) m_DialogueQueue.push(line);
                }

                m_UIState = UIState::WAITING_TEXT;
                m_TextWaitTimer = 15;
                ProcessNextMessage();

            } else {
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
            }
        }
    }
    // ==========================================
    // STATE 8: LEARN MOVE (forget an old move?)
    // ==========================================
    else if (m_UIState == UIState::LEARN_MOVE) {
        UpdateLearnMove();
    }
    // ==========================================
    // STATE 7: CATCH ANIMATION
    // ==========================================
    else if (m_UIState == UIState::CATCH_ANIMATION) {
            // Update the animator – it returns true only when fully finished
            bool finished = m_PokeballAnimator->Update();

            if (finished) {
                // NOW drain messages from BattleManager (they were queued during UseItem)
                bool sentToPC = false;
                if (m_PokeballAnimator->CatchSucceeded()) {
                    m_EnemyPokemon->SetCaughtBall(m_PendingBall);
                    sentToPC = !m_Player->ReceivePokemon(m_EnemyPokemon);
                }
                auto& msgQueue = m_BattleLogic->m_MessageQueue;
                while (!msgQueue.empty()) {
                    m_DialogueQueue.push(msgQueue.front());
                    msgQueue.pop();
                }
                if (sentToPC) {
                    m_DialogueQueue.push("Your party is full. " + m_EnemyPokemon->GetName() +
                                         " was sent to the PC!");
                }

                // Fallback if queue empty (safety)
                if (m_DialogueQueue.empty()) {
                    if (m_PokeballAnimator->CatchSucceeded())
                        m_DialogueQueue.push("Gotcha! " + m_EnemyPokemon->GetName() + " was caught!");
                    else
                        m_DialogueQueue.push("Oh no! The wild Pokémon broke free!");
                }

                // If catch failed, enemy gets a free attack
                if (!m_PokeballAnimator->CatchSucceeded()) {
                    m_EnemySprite->SetVisible(true);
                    BattleManager::TurnResult enemyResult = m_BattleLogic->ExecuteEnemyMove();
                    m_BattleLogic->SetState(BattleManager::BattleState::SELECTING_ACTION);
                    std::stringstream ss(enemyResult.message);
                    std::string line;
                    while (std::getline(ss, line, '\n'))
                        if (!line.empty()) m_DialogueQueue.push(line);
                }

                // Transition to WAITING_TEXT to show messages
                m_UIState = UIState::WAITING_TEXT;
                m_TextWaitTimer = 15;
                ProcessNextMessage();
            }
        }
    UpdateMenuVisibility();
    return true;
}

void BattleUI::Hide() {
    
    m_IsVisible = false;
    m_MoveBox->SetVisible(false);
    m_DialogueTextObj->SetVisible(false);
    m_Background->SetVisible(false);
    m_PlayerBase->SetVisible(false);
    m_EnemyBase->SetVisible(false);

    m_EnemySprite->SetVisible(false);
    m_PlayerSprite->SetVisible(false);
    m_EnemyPanel->SetVisible(false);
    m_PlayerPanel->SetVisible(false);
    m_PlayerLevelText->SetVisible(false);
    m_EnemyLevelText->SetVisible(false);
    if (m_EnemyHPBar) m_EnemyHPBar->SetVisible(false);
    if (m_PlayerHPBar) m_PlayerHPBar->SetVisible(false);
    if (m_PlayerEXPBar) m_PlayerEXPBar->SetVisible(false);
    if (m_PlayerHPTextObj) m_PlayerHPTextObj->SetVisible(false);
    
    // ADD THESE TWO LINES:
  
    
    // --- HIDE THE NEW UI ---
    if (m_EnemyHPBar) m_EnemyHPBar->SetVisible(false);
    if (m_PlayerHPBar) m_PlayerHPBar->SetVisible(false);
    if (m_PlayerEXPBar) m_PlayerEXPBar->SetVisible(false);
    if (m_PlayerHPTextObj) m_PlayerHPTextObj->SetVisible(false);
    if (m_PlayerLevelText) m_PlayerLevelText->SetVisible(false);
    if (m_EnemyLevelText) m_EnemyLevelText->SetVisible(false);
    if (m_PlayerNameObj) m_PlayerNameObj->SetVisible(false);
    if (m_EnemyNameObj) m_EnemyNameObj->SetVisible(false);
    if (m_PPTextObj) m_PPTextObj->SetVisible(false);
    if (m_MoveTypeTextObj) m_MoveTypeTextObj->SetVisible(false);
    m_DialogueBox->SetVisible(false);
    m_CommandBox->SetVisible(false);
    m_MenuCursor->SetVisible(false);
    
    for (int i = 0; i < 4; i++) {
        if (m_MoveTextObjs[i]) {
            m_MoveTextObjs[i]->SetVisible(false);
        }
    }
}

void BattleUI::UpdateCursorPosition() {
    float startX = 0.0f; 
    float startY = 0.0f; 
    float xOffset = 0.0f; 
    float yOffset = 0.0f; 

    if (m_UIState == UIState::MAIN_MENU) {
        startX = 200.0f; 
        startY = -230.0f; 
        xOffset = (m_CursorIndex % 2 == 1) ? 220.0f : 0.0f; 
        yOffset = (m_CursorIndex >= 2) ? -65.0f : 0.0f; 
    }
    else if (m_UIState == UIState::MOVE_MENU || m_UIState == UIState::LEARN_MOVE) {
        startX = -420.0f; 
        startY = -220.0f; 
        xOffset = (m_CursorIndex % 2 == 1) ? 300.0f : 0.0f; 
        yOffset = (m_CursorIndex >= 2) ? -65.0f : 0.0f; 
    }
    
    m_MenuCursor->m_Transform.translation = {startX + xOffset, startY + yOffset};
}

void BattleUI::UpdateMenuVisibility() {
    bool isLearnMove   = (m_UIState == UIState::LEARN_MOVE);
    bool isMainMenu    = (m_UIState == UIState::MAIN_MENU);
    bool isMoveMenu    = (m_UIState == UIState::MOVE_MENU) || (isLearnMove && m_LearnMoveChoosing);
    bool isWaitingText = (m_UIState == UIState::WAITING_TEXT) || (isLearnMove && !m_LearnMoveChoosing);
    
    m_CommandBox->SetVisible(isMainMenu);
    m_MoveBox->SetVisible(isMoveMenu);

    for (int i = 0; i < 4; i++) {
        if (m_MoveTextObjs[i]) {
            m_MoveTextObjs[i]->SetVisible(isMoveMenu);
        }
    }
    
    m_PPTextObj->SetVisible(isMoveMenu);
    m_MoveTypeTextObj->SetVisible(isMoveMenu);

    m_DialogueBox->SetVisible(isMainMenu || isWaitingText);
    m_DialogueTextObj->SetVisible(isMainMenu || isWaitingText);
    m_MenuCursor->SetVisible(isMainMenu || isMoveMenu);
}

void BattleUI::SetDialogue(const std::string& text) {
    m_DialogueText->SetText(text);

    glm::vec2 textSize = m_DialogueText->GetSize(); 
    
    float fixedLeftX = -580.0f; 
    float fixedTopY = -200.0f;  

    m_DialogueTextObj->m_Transform.translation.x = fixedLeftX + (textSize.x / 2.0f);
    m_DialogueTextObj->m_Transform.translation.y = fixedTopY - (textSize.y / 2.0f);
}

// =======================================================
// NEW HELPER: Keeps the left edge fixed while scaling!
// =======================================================
void BattleUI::UpdateBar(std::shared_ptr<Util::GameObject> bar, float percent, float leftEdgeX, float fixedY, float maxScale, bool isHPBar) {
    percent = std::clamp(percent, 0.0f, 1.0f);
    
    if (percent <= 0.0f) {
        bar->SetVisible(false);
        return; 
    } else {
        bar->SetVisible(true);
    }

    // --- COLOR LOGIC ---
    if (isHPBar) {
        if (percent > 0.50f) bar->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "bar_green.png"));
        else if (percent > 0.20f) bar->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "bar_yellow.png"));
        else bar->SetDrawable(ResourceManager::GetImageStore().Get(BATTLE_RES + "bar_red.png"));
    }

    // --- SCALING ---
    // Scale X proportionally
    bar->m_Transform.scale.x = maxScale * percent;
    
    // COMPLETELY REMOVED the hardcoded scale.y = 4.0f here so it keeps your constructor values!
    
    // --- POSITIONING ---
    // GetScaledSize already accounts for the new scale.x, so it is the true visual width.
    float exactVisualWidth = bar->GetScaledSize().x;
    
    // Shift the center right by EXACTLY half its new visual width (NO * percent here!)
    bar->m_Transform.translation.x = leftEdgeX + (exactVisualWidth / 2.0f);

    bar->m_Transform.translation.y = fixedY;
}

void BattleUI::ProcessNextMessage() {
    if (m_DialogueQueue.empty()) {
        m_UIState = UIState::MAIN_MENU;
        m_CursorIndex = 0;
        UpdateCursorPosition();
        SetDialogue("What will you do?");
        return;
    }

    // Peek at the front. If it's any kind of tag, ABORT.
    // Let State 4 handle the logic for tags.
    if (m_DialogueQueue.front().find("[") == 0) {
        m_UIState = UIState::WAITING_TEXT;
        return; 
    }

    // Since it's not a tag, it's safe to pop and display
    std::string text = m_DialogueQueue.front();
    m_DialogueQueue.pop();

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

// ============================================================================
// Helpers for PP, panels, move learning and evolution
// ============================================================================

void BattleUI::RunPlayerMove(int moveIndex) {
    BattleManager::TurnResult result = m_BattleLogic->SelectMove(moveIndex);
    m_AllowEXPAnimation = false;
    while (!m_DialogueQueue.empty()) m_DialogueQueue.pop();

    std::stringstream ss(result.message);
    std::string line;
    while (std::getline(ss, line, '\n'))
        if (!line.empty()) m_DialogueQueue.push(line);

    m_UIState       = UIState::WAITING_TEXT;
    m_TextWaitTimer = 15;
    ProcessNextMessage();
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

void BattleUI::RefreshPanels() {
    auto label = [](const std::shared_ptr<Pokemon>& p) {
        std::string s = p->GetName();
        std::string badge = Pokemon::GetStatusAbbrev(p->GetStatus());
        if (p->IsFainted()) badge = "FNT";
        if (!badge.empty()) s += " " + badge;
        return s;
    };

    if (m_PlayerPokemon) {
        m_PlayerNameText->SetText(label(m_PlayerPokemon));
        m_PlayerLevelTextDrawable->SetText(std::to_string(m_PlayerPokemon->GetLevel()));
        // Left edge of the name area in player_panel.png (x=14 of 137, drawn at 4.8x)
        float left = 340.0f + (14.0f - 68.5f) * 4.8f;
        m_PlayerNameObj->m_Transform.translation = { left + m_PlayerNameText->GetSize().x / 2.0f, -13.0f };
    }
    if (m_EnemyPokemon) {
        m_EnemyNameText->SetText(label(m_EnemyPokemon));
        m_EnemyLevelTextDrawable->SetText(std::to_string(m_EnemyPokemon->GetLevel()));
        // Left edge of the name area in enemy_panel.png (x=8 of 122, drawn at 5x)
        float left = -340.0f + (8.0f - 61.0f) * 5.0f;
        m_EnemyNameObj->m_Transform.translation = { left + m_EnemyNameText->GetSize().x / 2.0f, 295.0f };
    }
}

void BattleUI::RefreshPlayerSprite() {
    std::string pName = m_PlayerPokemon->GetName();
    std::transform(pName.begin(), pName.end(), pName.begin(), ::tolower);
    m_PlayerFrame1 = ResourceManager::GetImageStore().Get(POKEMON_RES + pName + "_back_1.png");
    m_PlayerFrame2 = ResourceManager::GetImageStore().Get(POKEMON_RES + pName + "_back_2.png");
    m_PlayerSprite->SetDrawable(m_PlayerFrame1);
}

void BattleUI::PushFront(const std::string& line) {
    std::queue<std::string> rest;
    rest.push(line);
    while (!m_DialogueQueue.empty()) {
        rest.push(m_DialogueQueue.front());
        m_DialogueQueue.pop();
    }
    m_DialogueQueue = std::move(rest);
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
        m_DialogueQueue.push("What? " + oldName + " is evolving!");
        if (p == m_PlayerPokemon) m_DialogueQueue.push("[REFRESH_PLAYER]");
        m_DialogueQueue.push("Congratulations! Your " + oldName + " evolved into " + p->GetName() + "!");
    }
    return any;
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

    if (Util::Input::IsKeyDown(Util::Keycode::UP) || Util::Input::IsKeyDown(Util::Keycode::DOWN)) {
        m_CursorIndex = (m_CursorIndex + 2) % 4;
        UpdateCursorPosition();
    }
    else if (Util::Input::IsKeyDown(Util::Keycode::LEFT) || Util::Input::IsKeyDown(Util::Keycode::RIGHT)) {
        if (m_CursorIndex % 2 == 0) m_CursorIndex++; else m_CursorIndex--;
        UpdateCursorPosition();
    }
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
void BattleUI::StartTrainerBattle(std::vector<std::shared_ptr<Pokemon>> playerParty,
                                  std::vector<std::shared_ptr<Pokemon>> enemyParty,
                                  const std::string& battleFlag) {
    m_BattleFlag = battleFlag;   // store it
    m_EnemyTeam = enemyParty;
    m_CurrentEnemyIndex = 0;

    if (m_EnemyTeam.empty()) {
        LOG_ERROR("CRASH PREVENTED: Enemy team is empty!");
        return;
    }
    if (!m_EnemyTeam[0]) {
        LOG_ERROR("CRASH PREVENTED: Enemy Pokemon is null!");
        return;
    }

    BeginBattle(playerParty, m_EnemyTeam[0], battleFlag, true);
}