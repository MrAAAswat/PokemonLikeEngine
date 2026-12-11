#include "PCMenu.hpp"
#include "ResourcePaths.hpp"
#include "ResourceManager.hpp"
#include "Util/Input.hpp"
#include "Util/Keycode.hpp"
#include <algorithm>

namespace {
    const std::string FONT = ResourcePath("/Fonts/power clear.ttf");

    std::shared_ptr<Util::GameObject> MakeObject(float z) {
        auto obj = std::make_shared<Util::GameObject>();
        obj->SetZIndex(z);
        obj->SetVisible(false);
        return obj;
    }

    const std::vector<std::string> MAIN_OPTIONS = { "Withdraw Pokemon", "Deposit Pokemon", "Close" };
    enum MainOption { WITHDRAW = 0, DEPOSIT = 1, CLOSE = 2 };

    std::string RowLabel(const Pokemon& p) {
        std::string label = p.GetName() + "   Lv. " + std::to_string(p.GetLevel());
        if (p.IsFainted()) {
            label += "   FNT";
        } else if (p.GetStatus() != StatusCondition::NONE) {
            label += "   " + Pokemon::GetStatusAbbrev(p.GetStatus());
        }
        return label;
    }
}

PCMenu::PCMenu(std::shared_ptr<Util::Renderer> renderer)
    : m_Renderer(renderer)
{
    m_Background = MakeObject(90.0f);
    m_Background->SetDrawable(ResourceManager::GetImageStore().Get(ResourcePath("/UI/itemstorage_bg.png")));
    m_Renderer->AddChild(m_Background);

    m_CursorUI = MakeObject(92.0f);
    m_CursorUI->SetDrawable(ResourceManager::GetImageStore().Get(ResourcePath("/UI/Cursor.png")));
    m_Renderer->AddChild(m_CursorUI);

    m_Preview = MakeObject(93.0f);
    m_Preview->m_Transform.scale = {1.5f, 1.5f};
    m_Preview->m_Transform.translation = {PREVIEW_X, PREVIEW_Y};
    m_Renderer->AddChild(m_Preview);

    for (int i = 0; i < VISIBLE_ROWS; ++i) {
        auto text = std::make_shared<Util::Text>(FONT, 22, " ", Util::Color(70, 70, 70));
        auto obj = MakeObject(91.0f);
        obj->SetDrawable(text);
        m_Renderer->AddChild(obj);
        m_RowTexts.push_back(text);
        m_RowObjs.push_back(obj);
    }

    m_InfoText = std::make_shared<Util::Text>(FONT, 24, " ", Util::Color(255, 255, 255));
    m_InfoObj = MakeObject(93.0f);
    m_InfoObj->SetDrawable(m_InfoText);
    m_Renderer->AddChild(m_InfoObj);
}

void PCMenu::Show(std::shared_ptr<Character> owner) {
    m_Owner = owner;
    m_Page = Page::MAIN;
    m_Cursor = 0;
    m_Scroll = 0;
    m_Message.clear();
    m_InputTimer = INPUT_DELAY;   // ignore the Z that opened the PC
    m_Visible = true;

    m_Background->SetVisible(true);
    m_InfoObj->SetVisible(true);
    Refresh();
}

void PCMenu::Hide() {
    m_Visible = false;
    m_Background->SetVisible(false);
    m_CursorUI->SetVisible(false);
    m_Preview->SetVisible(false);
    m_InfoObj->SetVisible(false);
    for (auto& obj : m_RowObjs) obj->SetVisible(false);
}

std::vector<std::shared_ptr<Pokemon>>& PCMenu::CurrentList() {
    return m_Page == Page::PARTY ? m_Owner->GetParty() : m_Owner->GetPCBox();
}

void PCMenu::SetMessage(const std::string& text) {
    m_Message = text;
}

void PCMenu::PlaceText(const std::shared_ptr<Util::GameObject>& obj,
                       const std::shared_ptr<Util::Text>& text, float left, float y) {
    glm::vec2 size = text->GetSize();
    obj->m_Transform.translation = { left + size.x / 2.0f, y - size.y / 2.0f };
}

void PCMenu::SetRow(int row, const std::string& text) {
    const bool used = !text.empty();
    m_RowTexts[row]->SetText(used ? text : " ");
    float y = START_Y - static_cast<float>(row) * LINE_SPACING;
    glm::vec2 size = m_RowTexts[row]->GetSize();
    m_RowObjs[row]->m_Transform.translation = { TEXT_LEFT_X + size.x / 2.0f, y };
    m_RowObjs[row]->SetVisible(used);
}

void PCMenu::OpenPage(Page page) {
    const Page previous = m_Page;
    m_Page = page;
    m_Scroll = 0;
    m_Message.clear();
    if (page == Page::MAIN) {
        // Come back with the cursor on the option that led to the page.
        m_Cursor = (previous == Page::BOX) ? WITHDRAW : DEPOSIT;
    } else {
        m_Cursor = 0;
    }
}

void PCMenu::RefreshMain() {
    const int options = static_cast<int>(MAIN_OPTIONS.size());
    m_Cursor = std::clamp(m_Cursor, 0, options - 1);
    for (int row = 0; row < VISIBLE_ROWS; ++row) {
        SetRow(row, row < options ? MAIN_OPTIONS[row] : "");
    }

    float y = START_Y - static_cast<float>(m_Cursor) * LINE_SPACING;
    m_CursorUI->m_Transform.translation = { CURSOR_X, y + 5.0f };
    m_CursorUI->SetVisible(true);
    m_Preview->SetVisible(false);

    std::string info = "POKEMON STORAGE PC\n";
    info += "Party: " + std::to_string(m_Owner->GetParty().size()) + "/" +
            std::to_string(Character::MAX_PARTY_SIZE) +
            "     Box: " + std::to_string(m_Owner->GetPCBox().size()) + " stored\n";
    info += m_Message.empty() ? "[Z] Select   [X] Close" : m_Message;
    m_InfoText->SetText(info);
    PlaceText(m_InfoObj, m_InfoText, INFO_LEFT_X, INFO_TOP_Y);
}

void PCMenu::Refresh() {
    if (m_Page == Page::MAIN) {
        RefreshMain();
        return;
    }

    auto& list = CurrentList();
    const int count = static_cast<int>(list.size());

    // Keep the cursor inside the list and the visible window around it.
    m_Cursor = std::clamp(m_Cursor, 0, std::max(0, count - 1));
    if (m_Cursor < m_Scroll) m_Scroll = m_Cursor;
    if (m_Cursor >= m_Scroll + VISIBLE_ROWS) m_Scroll = m_Cursor - VISIBLE_ROWS + 1;
    m_Scroll = std::clamp(m_Scroll, 0, std::max(0, count - VISIBLE_ROWS));

    for (int row = 0; row < VISIBLE_ROWS; ++row) {
        int index = m_Scroll + row;
        bool used = index < count && list[index];
        SetRow(row, used ? RowLabel(*list[index]) : "");
    }

    // Cursor and preview of the highlighted Pokemon
    std::shared_ptr<Pokemon> selected = (count > 0) ? list[m_Cursor] : nullptr;
    if (selected) {
        float y = START_Y - static_cast<float>(m_Cursor - m_Scroll) * LINE_SPACING;
        m_CursorUI->m_Transform.translation = { CURSOR_X, y + 5.0f };
        m_CursorUI->SetVisible(true);

        auto img = ResourceManager::GetImageStore().Get(
            ResourcePath("/Pokemon/") + selected->GetName() + "_front_1.png");
        m_Preview->SetDrawable(img);
        m_Preview->SetVisible(img != nullptr);
    } else {
        m_CursorUI->SetVisible(false);
        m_Preview->SetVisible(false);
    }

    // Info area: page, the highlighted Pokemon, then feedback or controls
    std::string info = (m_Page == Page::PARTY)
        ? "DEPOSIT - Party " + std::to_string(count) + "/" + std::to_string(Character::MAX_PARTY_SIZE) +
          "        [Right] Box >"
        : "WITHDRAW - Box: " + std::to_string(count) + " stored" + "        < [Left] Party";
    info += "\n";
    if (selected) {
        info += selected->GetName() + "  Lv. " + std::to_string(selected->GetLevel()) +
                "  " + selected->GetTypeString() +
                "  HP " + std::to_string(selected->GetCurrentHP()) + "/" +
                std::to_string(selected->GetMaxHP());
    } else {
        info += (m_Page == Page::PARTY) ? "Your party is empty." : "The box is empty.";
    }
    info += "\n";
    if (!m_Message.empty()) {
        info += m_Message;
    } else {
        info += (m_Page == Page::PARTY) ? "[Z] Deposit" : "[Z] Withdraw";
        info += "   [X] Back";
    }
    m_InfoText->SetText(info);
    PlaceText(m_InfoObj, m_InfoText, INFO_LEFT_X, INFO_TOP_Y);
}

bool PCMenu::Update() {
    if (!m_Visible) return true;

    if (m_InputTimer > 0) {
        --m_InputTimer;
        return false;
    }

    const bool back = Util::Input::IsKeyDown(Util::Keycode::X) || Util::Input::IsKeyDown(Util::Keycode::ESCAPE);
    const bool up   = Util::Input::IsKeyDown(Util::Keycode::UP)   || Util::Input::IsKeyDown(Util::Keycode::W);
    const bool down = Util::Input::IsKeyDown(Util::Keycode::DOWN) || Util::Input::IsKeyDown(Util::Keycode::S);

    // ── Main menu: Withdraw / Deposit / Close ──
    if (m_Page == Page::MAIN) {
        const int options = static_cast<int>(MAIN_OPTIONS.size());
        bool changed = false;
        if (back) {
            Hide();
            return true;
        }
        if (up)   { m_Cursor = (m_Cursor - 1 + options) % options; changed = true; }
        if (down) { m_Cursor = (m_Cursor + 1) % options;           changed = true; }
        if (Util::Input::IsKeyDown(Util::Keycode::Z)) {
            if (m_Cursor == CLOSE) {
                Hide();
                return true;
            }
            OpenPage(m_Cursor == WITHDRAW ? Page::BOX : Page::PARTY);
            changed = true;
        }
        if (changed) {
            m_Message.clear();
            Refresh();
            m_InputTimer = INPUT_DELAY;
        }
        return false;
    }

    // ── Party / box pages ──
    if (back) {
        OpenPage(Page::MAIN);
        Refresh();
        m_InputTimer = INPUT_DELAY;
        return false;
    }

    auto& list = CurrentList();
    const int count = static_cast<int>(list.size());
    bool changed = false;

    if (Util::Input::IsKeyDown(Util::Keycode::LEFT) || Util::Input::IsKeyDown(Util::Keycode::RIGHT) ||
        Util::Input::IsKeyDown(Util::Keycode::TAB) ||
        Util::Input::IsKeyDown(Util::Keycode::A) || Util::Input::IsKeyDown(Util::Keycode::D)) {
        m_Page = (m_Page == Page::PARTY) ? Page::BOX : Page::PARTY;
        m_Cursor = 0;
        m_Scroll = 0;
        m_Message.clear();
        changed = true;
    }
    else if (count > 0 && up) {
        m_Cursor = (m_Cursor - 1 + count) % count;
        m_Message.clear();
        changed = true;
    }
    else if (count > 0 && down) {
        m_Cursor = (m_Cursor + 1) % count;
        m_Message.clear();
        changed = true;
    }
    else if (count > 0 && Util::Input::IsKeyDown(Util::Keycode::Z)) {
        std::string name = list[m_Cursor]->GetName();
        if (m_Page == Page::PARTY) {
            if (m_Owner->DepositPokemon(m_Cursor)) {
                SetMessage(name + " was stored in the box.");
            } else {
                SetMessage("You can't deposit your last Pokemon that can battle!");
            }
        } else {
            if (m_Owner->WithdrawPokemon(m_Cursor)) {
                SetMessage(name + " joined your party.");
            } else {
                SetMessage("Your party is full!");
            }
        }
        changed = true;
    }

    if (changed) {
        Refresh();
        m_InputTimer = INPUT_DELAY;
    }
    return false;
}
