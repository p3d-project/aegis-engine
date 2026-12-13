#include "ui/UI.hpp"

#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace
{
constexpr std::uint32_t kHostKeyA = (1u << 0);
constexpr std::uint32_t kHostKeyB = (1u << 1);
constexpr std::uint32_t kHostKeyUp = (1u << 6);
constexpr std::uint32_t kHostKeyDown = (1u << 7);
constexpr std::uint32_t kHostKeyR = (1u << 8);
constexpr std::uint32_t kHostKeyL = (1u << 9);

bool isBlankNameChar(char c)
{
    return c == ' ' || c == '\0';
}
} // namespace

TEST(UIWidgetsTest, ListLoopsAnimatesSlideAndHandlesTimedSkippableAlerts)
{
    flatbuffers::FlatBufferBuilder fbb;
    std::vector<flatbuffers::Offset<flatbuffers::String>> items;
    items.push_back(fbb.CreateString("Load Game"));
    items.push_back(fbb.CreateString("Settings"));
    items.push_back(fbb.CreateString("Return to Title"));

    auto listDef = Types::CreateUIListDef(
        fbb, fbb.CreateVector(items), 0, 6, 12, 236, 251, true, 0, 256, true, true, -8, 140, 0, false, 1, 2, 0);
    auto listW = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("menu"), 10, 12, 31, true, Types::UIWidgetKind_UIListDef, listDef.Union());
    auto screen = Types::CreateUIScreenDef(fbb, fbb.CreateString("main_menu"), listW);
    fbb.Finish(screen);

    entt::registry reg;
    ASSERT_TRUE(loadUIScreenFromDef(reg, "main_menu", Types::GetUIScreenDef(fbb.GetBufferPointer())));
    showUIScreen(reg, "main_menu");

    auto* w = findUIWidget(reg, "main_menu", "menu");
    ASSERT_NE(w, nullptr);
    auto* list = etl::get_if<UIList>(&w->data());
    ASSERT_NE(list, nullptr);
    EXPECT_TRUE(list->slideAnim);
    EXPECT_EQ(list->moveSfxId, 1);
    EXPECT_EQ(list->selectSfxId, 2);
    EXPECT_EQ(list->cancelSfxId, 0);

    auto& ctx = getOrCreateUIContext(reg);
    ctx.dt = ae::math::div(ae::q20_12_t{1}, ae::q20_12_t{60});

    // Looping UP from 0 -> 2, triggers OutBack slide animation
    ctx.keysDown = kHostKeyUp;
    uiSystem(reg);
    EXPECT_EQ(list->selectedIndex, 2);
    EXPECT_EQ(list->slideOffsetX, -8);

    // Advance animation to completion (~10 frames @ 60fps > 140ms)
    ctx.keysDown = 0;
    for (int i = 0; i < 12; ++i)
    {
        uiSystem(reg);
    }
    EXPECT_EQ(list->slideOffsetX, 0);

    // Looping DOWN from 2 -> 0
    ctx.keysDown = kHostKeyDown;
    uiSystem(reg);
    EXPECT_EQ(list->selectedIndex, 0);

    // Show alert -> blocks navigation until dismissed by KEY_A
    bool alertDismissed = false;
    auto onDismiss = [&]() { alertDismissed = true; };
    list->onAlertDismissed = etl::delegate<void()>::create(onDismiss);
    showUIListAlert(*list, "Function not available", 120);

    ctx.keysDown = kHostKeyDown;
    uiSystem(reg);
    EXPECT_EQ(list->selectedIndex, 0); // blocked while alert is active
    EXPECT_TRUE(list->alertPrinted);

    ctx.keysDown = kHostKeyA;
    uiSystem(reg);
    EXPECT_TRUE(alertDismissed);
    EXPECT_EQ(list->alertFrames, 0);
}

TEST(UIWidgetsTest, NameEntryDualLineCursorBackspaceAndConfirm)
{
    flatbuffers::FlatBufferBuilder fbb;
    auto neDef = Types::CreateUINameEntryDefDirect(fbb, "contract_bg", 1, 243, 236);
    auto neW = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("name_entry"), 0, 0, 31, true, Types::UIWidgetKind_UINameEntryDef, neDef.Union());
    auto screen = Types::CreateUIScreenDef(fbb, fbb.CreateString("sign_contract"), neW);
    fbb.Finish(screen);

    entt::registry reg;
    ASSERT_TRUE(loadUIScreenFromDef(reg, "sign_contract", Types::GetUIScreenDef(fbb.GetBufferPointer())));
    showUIScreen(reg, "sign_contract");

    auto* w = findUIWidget(reg, "sign_contract", "name_entry");
    ASSERT_NE(w, nullptr);
    auto* ne = etl::get_if<UINameEntry>(&w->data());
    ASSERT_NE(ne, nullptr);

    std::string confirmedLast;
    std::string confirmedFirst;
    auto onConfirm = [&](etl::string_view l, etl::string_view f)
    {
        confirmedLast.assign(l.data(), l.size());
        confirmedFirst.assign(f.data(), f.size());
    };
    ne->onConfirm = etl::delegate<void(etl::string_view, etl::string_view)>::create(onConfirm);

    ne->loadNames("Yuki      ", "          ");
    EXPECT_TRUE(ne->isLastName);
    EXPECT_EQ(ne->index, 4);

    // Hardware KEY_A advances from last name -> first name (index 10), does NOT submit yet
    auto& ctx = getOrCreateUIContext(reg);
    ctx.keysDown = kHostKeyA;
    uiSystem(reg);
    EXPECT_FALSE(ne->isLastName);
    EXPECT_EQ(ne->index, 10);
    EXPECT_TRUE(confirmedFirst.empty());

    // Type "Makoto" into first name
    for (char c : std::string("Makoto"))
    {
        ne->writeCharacter(c);
    }
    EXPECT_EQ(ne->index, 16);

    // Backspace deletes 'o'
    ctx.keysDown = kHostKeyB;
    uiSystem(reg);
    EXPECT_EQ(ne->index, 15);
    EXPECT_EQ(ne->firstName[5], ' ');

    // Cursor L/R movement
    ctx.keysDown = kHostKeyL;
    uiSystem(reg);
    EXPECT_EQ(ne->index, 14);
    ctx.keysDown = kHostKeyR;
    uiSystem(reg);
    EXPECT_EQ(ne->index, 15);

    // Second KEY_A confirms both names
    ctx.keysDown = kHostKeyA;
    uiSystem(reg);
    EXPECT_EQ(confirmedLast.substr(0, 4), "Yuki");
    EXPECT_EQ(confirmedFirst.substr(0, 5), "Makot");
}

TEST(UIWidgetsTest, NameEntryLoadNamesBoundariesCursorWrapAndDataDrivenLabels)
{
    flatbuffers::FlatBufferBuilder fbb;
    auto neDef = Types::CreateUINameEntryDefDirect(
        fbb, "contract_bg", 1, 243, 236, 236, "Enter last name", "Enter first name", "OK");
    auto neW = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("name_entry"), 0, 0, 31, true, Types::UIWidgetKind_UINameEntryDef, neDef.Union());
    auto screen = Types::CreateUIScreenDef(fbb, fbb.CreateString("sign_contract"), neW);
    fbb.Finish(screen);

    entt::registry reg;
    ASSERT_TRUE(loadUIScreenFromDef(reg, "sign_contract", Types::GetUIScreenDef(fbb.GetBufferPointer())));

    auto* w = findUIWidget(reg, "sign_contract", "name_entry");
    ASSERT_NE(w, nullptr);
    auto* ne = etl::get_if<UINameEntry>(&w->data());
    ASSERT_NE(ne, nullptr);

    // Data-driven prompt & confirm labels from FlatBuffers
    EXPECT_EQ(ne->promptLine1, etl::string_view("Enter last name"));
    EXPECT_EQ(ne->promptLine2, etl::string_view("Enter first name"));
    EXPECT_EQ(ne->confirmLabel, etl::string_view("OK"));

    // Short C-strings (must not read past NUL terminator)
    ne->loadNames("Yuki", "");
    EXPECT_TRUE(ne->isLastName);
    EXPECT_EQ(ne->index, 4);
    EXPECT_EQ(etl::string_view(ne->lastName, 4), etl::string_view("Yuki"));
    for (int i = 4; i < 10; ++i)
    {
        EXPECT_TRUE(isBlankNameChar(ne->lastName[i]));
    }
    for (int i = 0; i < 10; ++i)
    {
        EXPECT_TRUE(isBlankNameChar(ne->firstName[i]));
    }

    // nullptr inputs
    ne->loadNames(nullptr, nullptr);
    EXPECT_TRUE(ne->isLastName);
    EXPECT_EQ(ne->index, 0);
    for (int i = 0; i < 10; ++i)
    {
        EXPECT_TRUE(isBlankNameChar(ne->lastName[i]));
        EXPECT_TRUE(isBlankNameChar(ne->firstName[i]));
    }

    ne->loadNames(nullptr, "Makoto");
    EXPECT_FALSE(ne->isLastName);
    EXPECT_EQ(ne->index, 16);
    EXPECT_EQ(etl::string_view(ne->firstName, 6), etl::string_view("Makoto"));

    ne->loadNames("Yuki", nullptr);
    EXPECT_TRUE(ne->isLastName);
    EXPECT_EQ(ne->index, 4);
    EXPECT_EQ(etl::string_view(ne->lastName, 4), etl::string_view("Yuki"));

    // Overlong strings (>10 chars) truncate safely at 10 chars
    ne->loadNames("ABCDEFGHIJKLMN", "0123456789XYZ");
    EXPECT_EQ(etl::string_view(ne->lastName, 10), etl::string_view("ABCDEFGHIJ"));
    EXPECT_EQ(etl::string_view(ne->firstName, 10), etl::string_view("0123456789"));
    EXPECT_FALSE(ne->isLastName);
    EXPECT_EQ(ne->index, 20);
    ne->writeCharacter('!');
    EXPECT_EQ(ne->index, 20);
    EXPECT_EQ(ne->firstName[9], '9');

    // Cursor wrap across index == 10 <-> 9
    ne->loadNames("Yuki", "");
    ASSERT_FALSE(ne->confirmAction());
    EXPECT_FALSE(ne->isLastName);
    EXPECT_EQ(ne->index, 10);

    // Moving left from index 10 crosses into last name (index == 9 -> end of last name)
    ne->moveCursorLeft();
    EXPECT_TRUE(ne->isLastName);
    EXPECT_EQ(ne->index, 4);

    // Moving right from index 9 crosses into first name (index == 10)
    ne->loadNames("123456789", "");
    EXPECT_TRUE(ne->isLastName);
    EXPECT_EQ(ne->index, 9);

    ne->moveCursorRight();
    EXPECT_FALSE(ne->isLastName);
    EXPECT_EQ(ne->index, 10);

    ne->moveCursorLeft();
    EXPECT_TRUE(ne->isLastName);
    EXPECT_EQ(ne->index, 9);

    // Writing the 10th character at index 9 wraps to first name (index == 10)
    ne->writeCharacter('0');
    EXPECT_EQ(ne->lastName[9], '0');
    EXPECT_FALSE(ne->isLastName);
    EXPECT_EQ(ne->index, 10);

    // Backspace at index 10 wraps back to last name and clears lastName[9]
    ne->backSpaceAction();
    EXPECT_TRUE(ne->isLastName);
    EXPECT_EQ(ne->lastName[9], ' ');
    EXPECT_EQ(ne->index, 9);
}

TEST(UIWidgetsTest, ConsumeUIKeysPreventsSameFrameReTriggerAndScreenShowMarksDirty)
{
    flatbuffers::FlatBufferBuilder fbb;
    auto lblDef = Types::CreateUILabelDefDirect(fbb, "Dorm", 236, true, 3, 3, 134, 19, false, 0);
    auto lblW = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("hud_location"), 5, 6, 31, true, Types::UIWidgetKind_UILabelDef, lblDef.Union());

    std::vector<flatbuffers::Offset<flatbuffers::String>> items;
    items.push_back(fbb.CreateString("Continue"));
    items.push_back(fbb.CreateString("Quit"));
    auto listDef = Types::CreateUIListDef(fbb, fbb.CreateVector(items), 0, 2, 16, 236, 237, true);
    auto listW = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("hud_list"), 8, 24, 31, true, Types::UIWidgetKind_UIListDef, listDef.Union());

    std::vector<flatbuffers::Offset<Types::UIWidgetDef>> children = {lblW, listW};
    auto emptyDef = Types::CreateUIEmptyDef(fbb);
    auto root = Types::CreateUIWidgetDef(fbb,
                                         fbb.CreateString("root"),
                                         0,
                                         0,
                                         31,
                                         true,
                                         Types::UIWidgetKind_UIEmptyDef,
                                         emptyDef.Union(),
                                         fbb.CreateVector(children));
    auto screen = Types::CreateUIScreenDef(fbb, fbb.CreateString("menu_hud"), root);
    fbb.Finish(screen);

    entt::registry reg;
    ASSERT_TRUE(loadUIScreenFromDef(reg, "menu_hud", Types::GetUIScreenDef(fbb.GetBufferPointer())));
    showUIScreen(reg, "menu_hud");

    auto* lblWidget = findUIWidget(reg, "menu_hud", "hud_location");
    ASSERT_NE(lblWidget, nullptr);
    auto* lbl = etl::get_if<UILabel>(&lblWidget->data());
    ASSERT_NE(lbl, nullptr);
    EXPECT_TRUE(lbl->dirty);

    auto* listWidget = findUIWidget(reg, "menu_hud", "hud_list");
    ASSERT_NE(listWidget, nullptr);
    auto* list = etl::get_if<UIList>(&listWidget->data());
    ASSERT_NE(list, nullptr);

    int selectCount = 0;
    int selectedIdx = -1;
    auto onSelect = [&](int idx)
    {
        ++selectCount;
        selectedIdx = idx;
    };
    list->onSelect = etl::delegate<void(int)>::create(onSelect);

    uiSystem(reg);
    EXPECT_FALSE(lbl->dirty);

    // Hiding and re-showing must mark label dirty again so VRAM/text redraws cleanly
    hideUIScreen(reg, "menu_hud");
    showUIScreen(reg, "menu_hud");
    EXPECT_TRUE(lbl->dirty);

    // Consuming KEY_A suppresses UIList::onSelect on this frame through uiSystem(reg)
    auto& ctx = getOrCreateUIContext(reg);
    ctx.keysDown = kHostKeyA;
    ctx.keysConsumed = 0;
    consumeUIKeys(reg, kHostKeyA);
    uiSystem(reg);
    EXPECT_EQ(selectCount, 0);
    EXPECT_EQ(selectedIdx, -1);

    // Next frame with unconsumed KEY_A fires UIList::onSelect
    ctx.keysDown = kHostKeyA;
    ctx.keysConsumed = 0;
    uiSystem(reg);
    EXPECT_EQ(selectCount, 1);
    EXPECT_EQ(selectedIdx, 0);
}
