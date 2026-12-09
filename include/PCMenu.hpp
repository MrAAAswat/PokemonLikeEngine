#pragma once
#include "Util/GameObject.hpp"
#include "Util/Text.hpp"
#include "Util/Renderer.hpp"
#include "Character.hpp"
#include <memory>
#include <vector>
#include <string>

// Pokemon storage PC. Opens on a menu (Withdraw / Deposit / Close).
// BOX page: Z withdraws the highlighted Pokemon. PARTY page: Z deposits it.
// LEFT/RIGHT or TAB switches page, X goes back to the menu (X there closes).
// Changes are made directly on the Character's party and PC box.
class PCMenu {
public:
    enum class Page { MAIN, PARTY, BOX };

    explicit PCMenu(std::shared_ptr<Util::Renderer> renderer);

    void Show(std::shared_ptr<Character> owner);
    void Hide();
    bool IsVisible() const { return m_Visible; }

    // Returns true when the player closes the PC.
    bool Update();

private:
    std::vector<std::shared_ptr<Pokemon>>& CurrentList();
    void Refresh();               // rebuild rows, title, cursor and info
    void RefreshMain();           // the Withdraw / Deposit / Close menu
    void OpenPage(Page page);
    void SetRow(int row, const std::string& text);
    void SetMessage(const std::string& text);
    void PlaceText(const std::shared_ptr<Util::GameObject>& obj,
                   const std::shared_ptr<Util::Text>& text, float left, float y);

    std::shared_ptr<Util::Renderer> m_Renderer;
    std::shared_ptr<Character> m_Owner;
    bool m_Visible = false;

    Page m_Page = Page::PARTY;
    int  m_Cursor = 0;      // index into the current list
    int  m_Scroll = 0;      // first visible row
    int  m_InputTimer = 0;
    std::string m_Message;  // feedback shown in the info area

    std::shared_ptr<Util::GameObject> m_Background;
    std::shared_ptr<Util::GameObject> m_CursorUI;
    std::shared_ptr<Util::GameObject> m_Preview;

    std::shared_ptr<Util::Text>       m_InfoText;
    std::shared_ptr<Util::GameObject> m_InfoObj;
    std::vector<std::shared_ptr<Util::Text>>       m_RowTexts;
    std::vector<std::shared_ptr<Util::GameObject>> m_RowObjs;

    static constexpr int   VISIBLE_ROWS   = 6;
    static constexpr int   INPUT_DELAY    = 10;
    // Layout calibrated to itemstorage_bg.png (same values as ShopMenu)
    static constexpr float START_Y        = 242.0f;
    static constexpr float LINE_SPACING   = 59.5f;
    static constexpr float TEXT_LEFT_X    = -220.0f;
    static constexpr float CURSOR_X       = -260.0f;
    static constexpr float PREVIEW_X      = -388.0f;
    static constexpr float PREVIEW_Y      = -250.0f;
    static constexpr float INFO_LEFT_X    = -300.0f;
    static constexpr float INFO_TOP_Y     = -195.0f;
};
