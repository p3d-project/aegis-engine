/**
 * @file    uiTypes.hpp
 * @brief   Defines UI types
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#pragma once
#include <cstddef>
#include <etl/delegate.h>
#include <etl/string.h>
#include <etl/string_view.h>
#include <etl/vector.h>
#include <etl/visitor.h>

inline constexpr std::size_t maxUIWidgets = 64;
inline constexpr std::size_t maxUIListItems = 16;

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
    int color = 236;
    bool subScreen = true;
    bool dirty = true;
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
    int bgLayer = -1;
    bool loaded = false;
};

/**
 * @brief Animated or portrait sprite widget (e.g. dialogue portraits, icons)
 */
struct UISprite
{
    etl::string_view assetPath;
    int spriteType = 0;
    int spriteVariant = 0;
    int spriteSize = 64;
    int colorFormat = 16;
    int priority = 1;
    bool subScreen = true;
    bool hflip = false;
    bool vflip = false;
    int oamIndex = -1;
    bool loaded = false;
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
    bool subScreen = true;
    bool useAltFont = false;
    bool clearBeforeDraw = true;
    bool dirty = true;
};

/**
 * @brief Selectable menu / item list widget with scrolling cursor navigation
 */
struct UIList
{
    etl::vector<etl::string_view, maxUIListItems> items;
    int selectedIndex = 0;
    int visibleCount = 6;
    int scrollOffset = 0;
    int lineSpacing = 16;
    int color = 236;
    int selectedColor = 237;
    bool subScreen = true;
    bool active = true;
    bool dirty = true;
    etl::string_view alertText;
    int alertFrames = 0;
    etl::delegate<void(int)> onSelect;
    etl::delegate<void(int)> onMove;
    etl::delegate<void()> onCancel;
};

/**
 * @brief On-screen keyboard widget wrapping Aegis 2 OnScreenKeyboard
 */
struct UIKeyboard
{
    etl::string_view bgPath;
    etl::string_view shiftBgPath;
    etl::string_view capsBgPath;
    int maxLength = 12;
    etl::string<32> buffer;
    bool active = true;
    etl::delegate<void(etl::string_view)> onSubmit;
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
