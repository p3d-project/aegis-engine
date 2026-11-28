/**
 * @file    ui_detail.hpp
 * @brief   Private UI construction types and functions
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#pragma once
#include "ui.hpp"
#include <etl/map.h>

namespace ui_detail
{
inline constexpr std::size_t maxLoadedUIs = 8;

// Holds the loaded UIs
extern etl::map<UIId, LoadedUI, maxLoadedUIs> loadedUIs;

/**
 * @brief Creates and stores a widget in a loaded UI.
 * @param ui UI instance that owns the widget.
 * @param x Horizontal position of the widget.
 * @param y Vertical position of the widget.
 * @param data Widget type and associated data.
 * @return Reference to the newly created widget.
 */
UIWidget& addWidget(LoadedUI& ui, int x, int y, UIWidgetData data);

/**
 * @brief Creates UI
 * @param id The UI to create
 */
LoadedUI createUI(UIId id);

/**
 * @brief Helper that constructs the main menu UI.
 * @return The UI instance containing the main menu widget tree.
 */
LoadedUI createMainMenuUI();
} // namespace ui_detail
