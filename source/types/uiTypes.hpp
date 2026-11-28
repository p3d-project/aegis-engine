/**
 * @file    uiTypes.hpp
 * @brief   Defines UI types
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#pragma once
#include <etl/delegate.h>
#include <etl/string_view.h>
#include <etl/vector.h>
#include <etl/visitor.h>
#include <memory>
#include <string>

class UIWidget;

inline constexpr std::size_t maxUIWidgets = 16;

/**
 * @brief Identifies a UI that can be loaded and rendered
 */
enum class UIId
{
    MainMenu
};

/**
 * @brief Owns a UI's widgets and keeps a pointer to its root widget.
 */
struct LoadedUI
{
    etl::vector<std::unique_ptr<UIWidget>, maxUIWidgets> widgets_;
    UIWidget* root_ = nullptr;
};

/**
 * @brief UI root
 */
struct UIRoot
{
};

/**
 * @brief UI button with click action
 */
struct UIButton
{
    int length;
    int width;
    etl::string_view label;
    etl::delegate<void()> onClick;
};

/**
 * @brief UI label
 */
struct UILabel
{
    etl::string_view text;
};

/**
 * @brief UI panel (grouping)
 */
struct UIPanel
{
    etl::string_view title;
};
