/**
 * @file    main_menu.cpp
 * @brief   Main menu UI construction and widget drawing
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#include "types/uiTypes.hpp"
#include "ui.hpp"
#include "uiDetail.hpp"

namespace ui_detail
{
LoadedUI createMainMenuUI()
{
    LoadedUI ui;
    UIWidget& title = addWidget(ui, 2, 0, UILabel("AEGIS Engine"));
    UIWidget& startStatus = addWidget(ui, 4, 0, UILabel("Ready"));
    UIWidget& start = addWidget(
        ui,
        2,
        1,
        UIButton(1, 12, "Start", etl::delegate<void()>::create(+[]() { printf("  [action: start clicked]\n"); })));
    UIWidget& panel = addWidget(ui, 0, 0, UIPanel("Main Menu"));
    UIWidget& quit = addWidget(
        ui,
        0,
        2,
        UIButton(1, 12, "Quit", etl::delegate<void()>::create(+[]() { printf("  [action: quit clicked]\n"); })));
    UIWidget& root = addWidget(ui, 0, 0, UIRoot());

    root.addChild(panel.addChild(title).addChild(start.addChild(startStatus))).addChild(quit);
    ui.root_ = &root;
    return ui;
}
} // namespace ui_detail
