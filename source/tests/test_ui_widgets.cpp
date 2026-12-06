#include "ui/ui.hpp"

#include <gtest/gtest.h>

namespace
{
constexpr std::uint32_t kHostKeyA = (1u << 0);
constexpr std::uint32_t kHostKeyB = (1u << 1);
constexpr std::uint32_t kHostKeyUp = (1u << 6);
constexpr std::uint32_t kHostKeyDown = (1u << 7);
constexpr std::uint32_t kHostKeyR = (1u << 8);
constexpr std::uint32_t kHostKeyL = (1u << 9);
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

TEST(UIWidgetsTest, ConsumeUIKeysPreventsSameFrameReTriggerAndScreenShowMarksDirty)
{
    flatbuffers::FlatBufferBuilder fbb;
    auto lblDef = Types::CreateUILabelDefDirect(fbb, "Dorm", 236, true, 3, 3, 134, 19, false, 0);
    auto lblW = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("hud_location"), 5, 6, 31, true, Types::UIWidgetKind_UILabelDef, lblDef.Union());
    auto screen = Types::CreateUIScreenDef(fbb, fbb.CreateString("menu_hud"), lblW);
    fbb.Finish(screen);

    entt::registry reg;
    ASSERT_TRUE(loadUIScreenFromDef(reg, "menu_hud", Types::GetUIScreenDef(fbb.GetBufferPointer())));
    showUIScreen(reg, "menu_hud");

    auto* w = findUIWidget(reg, "menu_hud", "hud_location");
    ASSERT_NE(w, nullptr);
    auto* lbl = etl::get_if<UILabel>(&w->data());
    ASSERT_NE(lbl, nullptr);
    EXPECT_TRUE(lbl->dirty);

    uiSystem(reg);
    EXPECT_FALSE(lbl->dirty);

    // Hiding and re-showing must mark label dirty again so VRAM/text redraws cleanly
    hideUIScreen(reg, "menu_hud");
    showUIScreen(reg, "menu_hud");
    EXPECT_TRUE(lbl->dirty);

    // Key consumption masks out KEY_X for the rest of the frame
    auto& ctx = getOrCreateUIContext(reg);
    ctx.keysDown = (1u << 10);
    ctx.keysConsumed = 0;
    consumeUIKeys(reg, (1u << 10));
    EXPECT_EQ(ctx.keysDown & ~ctx.keysConsumed, 0u);
}
