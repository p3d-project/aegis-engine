#include "ui/UI.hpp"

#include <gtest/gtest.h>
#include <vector>

TEST(UIScreenTest, BuildsTreeFromFlatBuffersAndDrivesListScrollAndCallbacks)
{
    flatbuffers::FlatBufferBuilder fbb;

    std::vector<flatbuffers::Offset<flatbuffers::String>> items;
    items.push_back(fbb.CreateString("Skill"));
    items.push_back(fbb.CreateString("Item"));
    items.push_back(fbb.CreateString("Persona"));
    items.push_back(fbb.CreateString("Save"));

    auto listDef = Types::CreateUIListDef(fbb, fbb.CreateVector(items), 0, 2, 16, 236, 237, true);
    auto listWidget = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("pause_list"), 16, 24, 31, true, Types::UIWidgetKind_UIListDef, listDef.Union());

    auto labelDef = Types::CreateUILabelDefDirect(fbb, "Dorm", 236, true);
    auto labelWidget = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("hud_title"), 8, 8, 31, true, Types::UIWidgetKind_UILabelDef, labelDef.Union());

    std::vector<flatbuffers::Offset<Types::UIWidgetDef>> children = {labelWidget, listWidget};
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

    auto screen = Types::CreateUIScreenDef(fbb, fbb.CreateString("pause_menu"), root);
    fbb.Finish(screen);

    entt::registry reg;
    ASSERT_TRUE(loadUIScreenFromDef(reg, "pause_menu", Types::GetUIScreenDef(fbb.GetBufferPointer())));
    showUIScreen(reg, "pause_menu", true); // deferred

    auto* listW = findUIWidget(reg, "pause_menu", "pause_list");
    ASSERT_NE(listW, nullptr);
    auto* list = etl::get_if<UIList>(&listW->data());
    ASSERT_NE(list, nullptr);
    ASSERT_EQ(list->items.size(), 4u);

    int selectedIdx = -1;
    int moveCount = 0;
    auto onSelectFn = [&](int idx) { selectedIdx = idx; };
    auto onMoveFn = [&](int) { ++moveCount; };
    list->onSelect = etl::delegate<void(int)>::create(onSelectFn);
    list->onMove = etl::delegate<void(int)>::create(onMoveFn);

    auto& ctx = getOrCreateUIContext(reg);
    ctx.keysDown = (1u << 7); // KEY_DOWN
    uiSystem(reg);
    EXPECT_EQ(list->selectedIndex, 1);
    EXPECT_EQ(list->scrollOffset, 0);

    uiSystem(reg); // scroll window (visibleCount=2) should advance to 1
    EXPECT_EQ(list->selectedIndex, 2);
    EXPECT_EQ(list->scrollOffset, 1);
    EXPECT_EQ(moveCount, 2);

    ctx.keysDown = (1u << 0); // KEY_A
    uiSystem(reg);
    EXPECT_EQ(selectedIdx, 2);
}

TEST(UIScreenTest, OamSlotAllocationFragmentationAndExhaustion)
{
    entt::registry reg;
    auto& ctx = getOrCreateUIContext(reg);

    // Invalid counts fail cleanly
    EXPECT_EQ(ctx.allocateOamSlots(true, 0), -1);
    EXPECT_EQ(ctx.allocateOamSlots(true, -3), -1);
    EXPECT_EQ(ctx.allocateOamSlots(true, UIContext::maxOamSlots + 1), -1);

    // Main and sub OAM pools are independent
    EXPECT_EQ(ctx.allocateOamSlots(false, 4), 0);
    EXPECT_EQ(ctx.allocateOamSlots(true, 4), 0);

    // Allocate contiguous blocks and fragment by releasing a middle block
    const int blockA = ctx.allocateOamSlots(true, 4); // [4..7]
    const int blockB = ctx.allocateOamSlots(true, 4); // [8..11]
    EXPECT_EQ(blockA, 4);
    EXPECT_EQ(blockB, 8);

    ctx.releaseOamSlots(true, blockA, 4);

    // Request larger than the 4-slot hole must skip to [12..16]
    EXPECT_EQ(ctx.allocateOamSlots(true, 5), 12);
    // Request fitting the hole reuses [4..7]
    EXPECT_EQ(ctx.allocateOamSlots(true, 4), 4);

    // Full exhaustion returns -1
    ctx.resetOamSlots();
    EXPECT_EQ(ctx.allocateOamSlots(true, UIContext::maxOamSlots), 0);
    EXPECT_EQ(ctx.allocateOamSlots(true, 1), -1);

    // Fragmentation exhaustion: two non-contiguous free slots cannot satisfy a 2-slot request
    ctx.releaseOamSlots(true, 10, 1);
    ctx.releaseOamSlots(true, 12, 1);
    EXPECT_EQ(ctx.allocateOamSlots(true, 2), -1);
    EXPECT_EQ(ctx.allocateOamSlots(true, 1), 10);
    EXPECT_EQ(ctx.allocateOamSlots(true, 1), 12);
    EXPECT_EQ(ctx.allocateOamSlots(true, 1), -1);

    // Reset restores full capacity on both screens
    ctx.resetOamSlots();
    EXPECT_EQ(ctx.allocateOamSlots(true, UIContext::maxOamSlots), 0);
    EXPECT_EQ(ctx.allocateOamSlots(false, UIContext::maxOamSlots), 0);
}

TEST(UIScreenTest, UnloadUIScreenReclaimsSpriteAndSpriteGroupOamSlots)
{
    flatbuffers::FlatBufferBuilder fbb;

    auto spriteDef = Types::CreateUISpriteDefDirect(fbb, "graphics/icon");
    auto spriteWidget = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("icon"), 8, 8, 31, true, Types::UIWidgetKind_UISpriteDef, spriteDef.Union());

    auto groupDef = Types::CreateUISpriteGroupDef(fbb, 1, true, 6);
    auto groupWidget = Types::CreateUIWidgetDef(
        fbb, fbb.CreateString("bust"), 0, 0, 31, true, Types::UIWidgetKind_UISpriteGroupDef, groupDef.Union());

    std::vector<flatbuffers::Offset<Types::UIWidgetDef>> children = {spriteWidget, groupWidget};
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
    auto screen = Types::CreateUIScreenDef(fbb, fbb.CreateString("hud"), root);
    fbb.Finish(screen);

    entt::registry reg;
    ASSERT_TRUE(loadUIScreenFromDef(reg, "hud", Types::GetUIScreenDef(fbb.GetBufferPointer())));

    auto& ctx = getOrCreateUIContext(reg);
    auto* iconW = findUIWidget(reg, "hud", "icon");
    auto* bustW = findUIWidget(reg, "hud", "bust");
    ASSERT_NE(iconW, nullptr);
    ASSERT_NE(bustW, nullptr);

    auto* sp = etl::get_if<UISprite>(&iconW->data());
    auto* sg = etl::get_if<UISpriteGroup>(&bustW->data());
    ASSERT_NE(sp, nullptr);
    ASSERT_NE(sg, nullptr);
    EXPECT_EQ(sg->maxSprites, 6);

    sp->oamIndex = ctx.allocateOamSlots(sp->subScreen, 1);
    sg->startOamIndex = ctx.allocateOamSlots(sg->subScreen, sg->maxSprites);
    EXPECT_EQ(sp->oamIndex, 0);
    EXPECT_EQ(sg->startOamIndex, 1);

    // Reserve a sentinel slot and fill all remaining sub OAM slots
    const int sentinel = ctx.allocateOamSlots(true, 1);
    EXPECT_EQ(sentinel, 7);
    const int rest = ctx.allocateOamSlots(true, UIContext::maxOamSlots - 8);
    EXPECT_EQ(rest, 8);
    EXPECT_EQ(ctx.allocateOamSlots(true, 1), -1);

    // Unloading the screen must reclaim [0..6] (1 + 6 slots) without touching [7..127]
    unloadUIScreen(reg, "hud");
    EXPECT_EQ(ctx.allocateOamSlots(true, 8), -1);
    EXPECT_EQ(ctx.allocateOamSlots(true, 7), 0);
    EXPECT_EQ(ctx.allocateOamSlots(true, 1), -1);
}
