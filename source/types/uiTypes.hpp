/**
 * @file    uiTypes.hpp
 * @brief   Defines UI types
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#pragma once
#include <cstddef>
#include <etl/delegate.h>
#include <etl/string_view.h>
#include <etl/vector.h>
#include <etl/visitor.h>

inline constexpr std::size_t maxUIWidgets = 16;
inline constexpr std::size_t maxUIListItems = 12;

/**
 * @brief Identifies a UI that can be loaded and rendered
 */
enum class UIScreenId
{
    MainMenu
};

/**
 * @brief Empty UI container
 */
struct UIEmpty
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

/**
 * @brief 2D image or background graphic widget
 */
struct UIImage
{
    etl::string_view assetPath;
    int width = 0;
    int height = 0;
    bool subScreen = false;
};

/**
 * @brief Animated or portrait sprite widget (e.g. dialogue portraits, icons)
 */
struct UISprite
{
    etl::string_view assetPath;
    int spriteType = 0;
    int spriteVariant = 0;
    int priority = 1;
    bool hflip = false;
    bool vflip = false;
};

/**
 * @brief Multi-line / typewriter text area widget (e.g. dialogue box, descriptions)
 */
struct UITextBox
{
    etl::string_view text;
    etl::string_view fontName;
    int fontSize = 12;
    int width = 240;
    int height = 48;
    int color = 236;
    int letterSpacing = 0;
    int lineSpacing = 2;
    int spaceWidth = 4;
    bool typewriter = false;
    bool hyphenate = false;
};

/**
 * @brief Selectable menu / item list widget with cursor navigation
 */
struct UIList
{
    etl::vector<etl::string_view, maxUIListItems> items;
    int selectedIndex = 0;
    etl::delegate<void(int)> onSelect;
    etl::delegate<void()> onCancel;
};

/**
 * @brief Progress / meter bar widget (e.g. HP, SP, loading)
 */
struct UIProgressBar
{
    int current = 0;
    int max = 100;
    int width = 64;
    int height = 8;
    int fillColor = 237;
    int bgColor = 235;
};

/**
 * @brief Touchscreen hit-region widget
 */
struct UITouchArea
{
    int width = 0;
    int height = 0;
    etl::delegate<void(int, int)> onTouch;
};

/**
 * @brief Menu container with focus/active state and cancel callback
 */
struct UIMenuContainer
{
    etl::string_view title;
    bool active = true;
    etl::delegate<void()> onCancel;
};
