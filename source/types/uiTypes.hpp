/**
 * @file    uiTypes.hpp
 * @brief   Defines UI widget data structs
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <etl/delegate.h>
#include <etl/string.h>
#include <etl/string_view.h>
#include <etl/vector.h>
#include <etl/visitor.h>

#ifdef __NDS__
#include "types/GraphicsTypes.hpp"
#include <nds.h>
#endif

inline constexpr std::size_t maxUIWidgets = 64;
inline constexpr std::size_t maxUIListItems = 32;
inline constexpr std::size_t maxUISpriteGroupItems = 12;

/**
 * @brief Identifies a UI that can be loaded and rendered
 */
enum class UIScreenId
{
    MainMenu
};

/**
 * @brief Screen-level affine transform parameters (for oamRotateScale slots 1..N)
 */
struct UISpriteTransform
{
    int angle = 0;
    int sx = 256;
    int sy = 256;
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
    int length = 0;
    int width = 0;
    etl::string_view label;
    etl::delegate<void()> onClick;
};

/**
 * @brief UI label with optional clear rectangle, bold style, and font role
 */
struct UILabel
{
    etl::string_view text;
    int color = 236;
    bool subScreen = true;
    int clearX = 0;
    int clearY = 0;
    int clearW = 0;
    int clearH = 0;
    bool bold = false;
    int fontRole = 0; // 0 = textSub/textMain, 1 = textSubAlt, 2 = textSubOptions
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
 * @brief 2D background graphic widget with optional sprite-palette copy and alt variant
 */
struct UIImage
{
    etl::string_view assetPath;
    int width = 0;
    int height = 0;
    bool subScreen = false;
    int bgLayer = -1;
    bool copyToSpritePalette = false;
    etl::string_view altAssetPath;
    int activeVariant = 0; // 0 = assetPath, 1 = altAssetPath
    int resolvedBgId = -1;
    bool loaded = false;
};

/**
 * @brief Hardware OAM sprite widget (supports 16/256 color, palette slots, flips, affine, animatable offsets)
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
    int spriteWidth = 0;
    int spriteHeight = 0;
    int paletteSlot = 0;
    bool copyPalette = false;
    etl::string_view altPalettePath;
    int activePalette = 0; // 0 = primary, 1 = altPalettePath
    int affineIndex = -1;  // -1 = hflip/vflip, 0 = none, 1..31 = affine transform slot
    bool sizeDouble = false;
    bool mosaic = false;
    int offsetX = 0;
    int offsetY = 0;
    int oamIndex = -1;
    bool loaded = false;
    bool paletteDirty = false;
#ifdef __NDS__
    u16* gfx = nullptr;
    GraphicAsset asset{};
    GraphicAsset altPalAsset{};
#endif
};

/**
 * @brief Single sprite entry inside a UISpriteGroup (e.g., composite character bust piece)
 */
struct UISpriteGroupItem
{
    etl::string<96> assetPath;
    int x = 0;
    int y = 0;
    int width = 64;
    int height = 64;
    int colorFormat = 16;
    int priority = 2;
    bool hflip = false;
    bool vflip = false;
};

/**
 * @brief Dynamic composite OAM sprite group (e.g., dialogue character busts with focus animation)
 */
struct UISpriteGroup
{
    int paletteSlot = 1;
    bool subScreen = true;
    int maxSprites = static_cast<int>(maxUISpriteGroupItems);
    int startOamIndex = -1;
    int activeCount = 0;
    int offsetX = 0;
    int offsetY = 0;
    bool dirty = false;
    bool clearRequested = false;
    etl::vector<UISpriteGroupItem, maxUISpriteGroupItems> items;
#ifdef __NDS__
    u16* gfxSlots[maxUISpriteGroupItems] = {};
#endif
};

/**
 * @brief Multi-line / typewriter text area widget (supports pagination maxX/maxY and hyphenation)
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
    bool bold = false;
    int fontRole = 0;
    bool clearBeforeDraw = true;
    bool dirty = true;
};

/**
 * @brief Selectable menu / item list widget with looping cursor, slide animation, blinking header, alerts, and SFX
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
    int fontRole = 0;
    int clearWidth = 256;
    bool clearBeforeDraw = true;

    // Selection X-slide animation (matches original UIMenu: -8 -> 0 over 140ms OutBack)
    bool slideAnim = false;
    int slideFromX = -8;
    int slideDurationMs = 140;
    int slideOffsetX = 0;
    bool slideTriggerPending = false;
    bool slideWasMoving = false;

    // Optional blinking header (matches original UIMenu::pauseMessage at (0, 0))
    etl::string_view headerText;
    bool blinkHeader = false;

    // Optional built-in SFX IDs (-1 = none)
    int moveSfxId = -1;
    int selectSfxId = -1;
    int cancelSfxId = -1;

    // Optional prefixes (default empty = no ASCII prefix)
    etl::string_view selectedPrefix;
    etl::string_view unselectedPrefix;

    bool active = true;
    bool dirty = true;

    // Timed / skippable alert (2s = 120 frames at 60fps)
    etl::string_view alertText;
    int alertFrames = 0;
    bool alertPrinted = false;

    etl::delegate<void(int)> onSelect;
    etl::delegate<void(int)> onMove;
    etl::delegate<void()> onCancel;
    etl::delegate<void()> onAlertDismissed;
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
 * @brief Dual-line 10+10 name entry widget with blinking underline cursor, shift/caps BG swap, touch + A/B/L/R
 */
struct UINameEntry
{
    etl::string_view bgWidgetId;
    int touchSfxId = -1;
    int cursorColor = 243;
    int textColor = 236;

    char lastName[10] = {' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
    char firstName[10] = {' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
    bool isLastName = true;
    int index = 0;
    bool isShift = false;
    bool isCapsLock = false;
    bool cursorRendered = false;
    bool active = true;
    bool dirty = true;
    bool statusDirty = true;
    bool bgDirty = false;
    bool cursorDirty = true;

    etl::delegate<void(etl::string_view, etl::string_view)> onConfirm;

    void sendCursorToEndOfLastName()
    {
        index = 0;
        for (int i = 9; i >= 0; --i)
        {
            if (lastName[i] != ' ' && lastName[i] != '\0')
            {
                index = i + 1;
                break;
            }
        }
    }

    void loadNames(const char* last, const char* first)
    {
        for (int i = 0; i < 10; ++i)
        {
            lastName[i] = (last && last[i] != '\0') ? last[i] : ' ';
            firstName[i] = (first && first[i] != '\0') ? first[i] : ' ';
        }
        isShift = false;
        isCapsLock = false;
        isLastName = true;
        index = 0;

        bool endFound = false;
        for (int i = 9; i >= 0; --i)
        {
            if (firstName[i] != ' ' && firstName[i] != '\0')
            {
                endFound = true;
                index = i + 11;
                isLastName = false;
                break;
            }
        }
        if (!endFound)
        {
            sendCursorToEndOfLastName();
        }
        dirty = true;
        statusDirty = true;
        cursorDirty = true;
        bgDirty = true;
    }

    void writeCharacter(char c)
    {
        if (isShift)
        {
            isShift = false;
            bgDirty = true;
        }
        if (index < 10)
        {
            lastName[index] = c;
            ++index;
            if (index == 10)
            {
                isLastName = false;
                statusDirty = true;
            }
        }
        else if (index < 20)
        {
            firstName[index - 10] = c;
            ++index;
        }
        dirty = true;
        cursorDirty = true;
    }

    void backSpaceAction()
    {
        if (index == 0)
        {
            return;
        }
        if (isLastName)
        {
            lastName[--index] = ' ';
        }
        else
        {
            if (index != 10)
            {
                firstName[--index - 10] = ' ';
            }
            else
            {
                --index;
                isLastName = true;
                statusDirty = true;
                lastName[9] = ' ';
                sendCursorToEndOfLastName();
            }
        }
        dirty = true;
        cursorDirty = true;
    }

    void moveCursorLeft()
    {
        if (index > 0)
        {
            --index;
            if (index == 9)
            {
                isLastName = true;
                statusDirty = true;
                sendCursorToEndOfLastName();
            }
        }
        cursorDirty = true;
    }

    void moveCursorRight()
    {
        if (index < 19)
        {
            ++index;
            if (index == 10)
            {
                isLastName = false;
                statusDirty = true;
            }
        }
        cursorDirty = true;
    }

    bool confirmAction()
    {
        if (isLastName)
        {
            isLastName = false;
            index = 10;
            statusDirty = true;
            cursorDirty = true;
            return false;
        }
        if (onConfirm.is_valid())
        {
            onConfirm(etl::string_view(lastName, 10), etl::string_view(firstName, 10));
        }
        return true;
    }

    void toggleShift()
    {
        isShift = !isShift;
        bgDirty = true;
    }

    void toggleCapsLock()
    {
        isCapsLock = !isCapsLock;
        bgDirty = true;
    }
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
 * @brief Touchscreen hit-region widget (inclusive bounds)
 */
struct UITouchArea
{
    int width = 0;
    int height = 0;
    int touchSfxId = -1;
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
