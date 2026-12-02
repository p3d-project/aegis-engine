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
extern etl::map<UIScreenId, UIWidgetTree, maxLoadedUIs> loadedUIs;

/**
 * @brief Creates and stores a widget in a loaded UI.
 * @param ui UI instance that owns the widget.
 * @param x Horizontal position of the widget.
 * @param y Vertical position of the widget.
 * @param data Widget type and associated data.
 * @return Reference to the newly created widget.
 */
UIWidget& addWidget(UIWidgetTree& ui, int x, int y, UIWidgetData data);

/**
 * @brief Populates a UI instance in-place.
 * @param id The UI to create
 * @param ui Target UIWidgetTree owned by loadedUIs
 * @return true if the UI was recognized and populated, false otherwise
 */
bool createUI(UIScreenId id, UIWidgetTree& ui);

/**
 * @brief Helper that constructs the main menu UI in-place.
 * @param ui Target UIWidgetTree instance to populate.
 */
void createMainMenuUI(UIWidgetTree& ui);
} // namespace ui_detail
