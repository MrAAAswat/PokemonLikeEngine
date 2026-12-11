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
    m_DialogueQueue.clear();
    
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

// One frame of the battle screen. Each state's handler returns true to end
// the frame straight away (it skips the menu-visibility refresh below).
//   Fight menus, move learning: BattleUIFight.cpp
//   Bag and catching:            BattleUIBag.cpp
//   Party menu:                  BattleUIParty.cpp
//   Event queue, win/loss:       BattleUIMessages.cpp
bool BattleUI::Update() {
    if (!m_IsVisible) return false;

    // BattleAnimator owns the only AnimationPlayer and its clock.
    if (!m_IsSlidingIn && !m_IsIntroAnimating) {
        m_Animator->Update(16.6f);
    }
    UpdateHud();

    bool endFrame = false;
    switch (m_UIState) {
        case UIState::ANIMATING:       UpdateIntro(); break;
        case UIState::MAIN_MENU:       endFrame = UpdateMainMenu(); break;
        case UIState::MOVE_MENU:       endFrame = UpdateMoveMenu(); break;
        case UIState::WAITING_TEXT:    endFrame = UpdateWaitingText(); break;
        case UIState::BAG_MENU:        endFrame = UpdateBagMenu(); break;
        case UIState::POKEMON_MENU:    endFrame = UpdatePokemonMenu(); break;
        case UIState::LEARN_MOVE:      UpdateLearnMove(); break;
        case UIState::CATCH_ANIMATION: UpdateCatchAnimation(); break;
    }
    if (!endFrame) UpdateMenuVisibility();
    return true;
}

// HP and EXP bars ease toward the Pokemon's real values.
void BattleUI::UpdateHud() {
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
}

// Sprites slide in, then both Pokemon animate once before the command menu.
void BattleUI::UpdateIntro() {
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

void BattleUI::RefreshEnemySprite() {
    std::string enemyName = m_EnemyPokemon->GetName();
    std::transform(enemyName.begin(), enemyName.end(), enemyName.begin(), ::tolower);
    m_EnemyFrame1 = ResourceManager::GetImageStore().Get(POKEMON_RES + enemyName + "_front_1.png");
    m_EnemyFrame2 = ResourceManager::GetImageStore().Get(POKEMON_RES + enemyName + "_front_2.png");
    m_EnemySprite->SetDrawable(m_EnemyFrame1);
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