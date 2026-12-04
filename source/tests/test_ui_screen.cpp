#include "ui/ui.hpp"

#include <gtest/gtest.h>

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
