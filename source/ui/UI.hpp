/**
 * @file    UI.hpp
 * @brief   Defines UIWidget, UIWidgetTree, UIContext, and data-driven UI lifecycle.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "types/Types.hpp"
#include "types/UITypes.hpp"
#include "uiAnimation/UIAnimator.hpp"
#include "uiTypes_generated.h"
#include <array>
#include <cstdint>
#include <entt/entt.hpp>
#include <etl/array.h>
#include <etl/span.h>
#include <etl/string.h>
#include <etl/variant.h>
#include <etl/vector.h>
#include <string>
#include <vector>

namespace aegis::components
{
struct TextLayer;
}

namespace aegis::resources
{
class GraphicLoader;
}

inline constexpr std::size_t maxLoadedUIScreens = 8;
inline constexpr std::size_t maxUIAffineTransforms = 8;

using UIWidgetData = etl::variant<UIEmpty,
                                  UIButton,
                                  UILabel,
                                  UIPanel,
                                  UIImage,
                                  UISprite,
                                  UITextBox,
                                  UIList,
                                  UIProgressBar,
                                  UITouchArea,
                                  UISpriteGroup,
                                  UINameEntry>;

/**
 * @brief Base UI widget node storing position, visibility, variant payload, and child pointers.
 */
class UIWidget
{
  public:
    /**
     * @brief Constructs a UIWidget with position, variant payload, and optional identifier.
     * @param x Horizontal screen position in pixels.
     * @param y Vertical screen position in pixels.
     * @param data Variant payload describing widget type and state.
     * @param id Optional lookup identifier within its owning UIWidgetTree.
     */
    UIWidget(int x, int y, UIWidgetData data, std::string id = "")
        : x_(x), y_(y), id_(std::move(id)), data_(std::move(data))
    {
    }

    /**
     * @brief Attaches a child widget to this widget's draw hierarchy.
     * @param child Child widget reference (owned by the same UIWidgetTree).
     * @return Reference to this widget for chaining.
     */
    UIWidget& addChild(UIWidget& child);

    /**
     * @brief Draws this widget and recursively draws visible children.
     * @param registry Active EnTT registry.
     */
    void draw(entt::registry& registry);

    int x() const
    {
        return x_;
    }

    int y() const
    {
        return y_;
    }

    int& xRef()
    {
        return x_;
    }

    int& yRef()
    {
        return y_;
    }

    int& alphaRef()
    {
        return alpha_;
    }

    bool visible() const
    {
        return visible_;
    }

    void setVisible(bool visible)
    {
        visible_ = visible;
    }

    const std::string& id() const
    {
        return id_;
    }

    UIWidgetData& data()
    {
        return data_;
    }

    const UIWidgetData& data() const
    {
        return data_;
    }

  private:
    int x_, y_;
    int alpha_ = 31;
    bool visible_ = true;
    std::string id_;
    UIWidgetData data_;
    etl::vector<UIWidget*, ae::EngineLimits::maxUIWidgetChildren> children_;

    void onDraw(entt::registry& registry, UIEmpty& widget);
    void onDraw(entt::registry& registry, UIButton& widget);
    void onDraw(entt::registry& registry, UILabel& widget);
    void onDraw(entt::registry& registry, UIPanel& widget);
    void onDraw(entt::registry& registry, UIImage& widget);
    void onDraw(entt::registry& registry, UISprite& widget);
    void onDraw(entt::registry& registry, UITextBox& widget);
    void onDraw(entt::registry& registry, UIList& widget);
    void onDraw(entt::registry& registry, UIProgressBar& widget);
    void onDraw(entt::registry& registry, UITouchArea& widget);
    void onDraw(entt::registry& registry, UISpriteGroup& widget);
    void onDraw(entt::registry& registry, UINameEntry& widget);
};

/**
 * @brief Owns a UI screen's widgets in-place, keeps a root pointer, and drives UI animations.
 */
struct UIWidgetTree
{
    etl::vector<UIWidget, maxUIWidgets> widgets_; ///< In-place widget storage.
    UIWidget* root_ = nullptr;                    ///< Root node pointer.
    UIAnimator animator_;                         ///< Per-screen UIAnimator instance.

    /**
     * @brief Finds a widget inside this tree by string identifier.
     * @param widgetId Identifier to search for.
     * @return Pointer to matching UIWidget, or nullptr if not found.
     */
    UIWidget* findById(const std::string& widgetId);
};

/**
 * @brief A single data-driven UI screen slot stored in UIContext.
 */
struct LoadedUIScreen
{
    bool inUse = false;                                                     ///< True when this slot holds a screen.
    etl::string<32> name;                                                   ///< Screen lookup name.
    std::vector<uint8_t> buffer;                                            ///< Load-time FlatBuffers backing buffer.
    UIWidgetTree tree;                                                      ///< Widget hierarchy and animator.
    bool visible = false;                                                   ///< Whether currently rendered.
    bool active = false;                                                    ///< Whether currently receiving input.
    bool clearTextOnHide = true;                                            ///< Whether hiding clears sub text.
    etl::vector<UISpriteTransform, maxUIAffineTransforms> affineTransforms; ///< Screen affine matrices (slots 1..N).
};

/**
 * @brief ECS context (stored in registry.ctx()) owning hardware UI bindings and data-driven screens.
 */
struct UIContext
{
    etl::array<LoadedUIScreen, maxLoadedUIScreens> screens;       ///< Fixed-capacity screen slots (stable addresses).
    etl::vector<etl::string<32>, maxLoadedUIScreens> pendingShow; ///< Deferred show queue applied at VBlank.
    etl::vector<etl::string<32>, maxLoadedUIScreens> pendingHide; ///< Deferred hide queue applied at VBlank.

    uint32_t keysDown = 0;             ///< Newly pressed keys this frame.
    uint32_t keysHeld = 0;             ///< Currently held keys this frame.
    uint32_t keysConsumed = 0;         ///< Key bits consumed by UI widgets this frame.
    uint32_t frameCount = 0;           ///< Monotonic UI frame counter.
    ae::q20_12_t dt = ae::q20_12_t{0}; ///< Fixed-point frame delta time in seconds.

    std::array<int, 2> bgMain = {-1, -1};          ///< Main screen BG handles.
    std::array<int, 3> bgSub = {-1, -1, -1};       ///< Sub screen BG handles.
    UIWidgetTree* activeDrawingTree = nullptr;     ///< Tree currently being drawn.
    LoadedUIScreen* activeDrawingScreen = nullptr; ///< Screen currently being drawn.

    aegis::resources::GraphicLoader* graphics = nullptr;    ///< Shared graphics loader component.
    aegis::components::TextLayer* textMain = nullptr;       ///< Main screen primary text component.
    aegis::components::TextLayer* textSub = nullptr;        ///< Sub screen primary text component (ui_role 2).
    aegis::components::TextLayer* textSubAlt = nullptr;     ///< Sub screen alternate text component (ui_role 3).
    aegis::components::TextLayer* textSubOptions = nullptr; ///< Sub screen options text component (ui_role 4).
    uint16_t* textSubVideoBuffer = nullptr;                 ///< Sub screen 8bpp text bitmap pointer.
    static constexpr int maxOamSlots = 128;                 ///< Hardware OAM slot count per engine.
    std::array<bool, maxOamSlots> oamUsedMain = {};         ///< Occupied main OAM slots.
    std::array<bool, maxOamSlots> oamUsedSub = {};          ///< Occupied sub OAM slots.

    /**
     * @brief Allocates a contiguous range of @p count OAM slots for the requested engine.
     * @param subScreen True for sub OAM, false for main OAM.
     * @param count Number of contiguous slots required.
     * @return Starting slot index, or -1 if no contiguous range is available.
     */
    int allocateOamSlots(bool subScreen, int count = 1)
    {
        if (count <= 0 || count > maxOamSlots)
        {
            return -1;
        }
        auto& used = subScreen ? oamUsedSub : oamUsedMain;
        int runStart = 0;
        int runLen = 0;
        for (int i = 0; i < maxOamSlots; ++i)
        {
            if (!used[i])
            {
                if (runLen == 0)
                {
                    runStart = i;
                }
                ++runLen;
                if (runLen == count)
                {
                    for (int j = runStart; j < runStart + count; ++j)
                    {
                        used[j] = true;
                    }
                    return runStart;
                }
            }
            else
            {
                runLen = 0;
            }
        }
        return -1;
    }

    /**
     * @brief Releases a previously allocated contiguous range of OAM slots.
     * @param subScreen True for sub OAM, false for main OAM.
     * @param startIndex Starting OAM slot index.
     * @param count Number of contiguous slots to release.
     */
    void releaseOamSlots(bool subScreen, int startIndex, int count = 1)
    {
        if (startIndex < 0 || count <= 0)
        {
            return;
        }
        auto& used = subScreen ? oamUsedSub : oamUsedMain;
        const int end = (startIndex + count < maxOamSlots) ? (startIndex + count) : maxOamSlots;
        for (int i = startIndex; i < end; ++i)
        {
            used[i] = false;
        }
    }

    /**
     * @brief Marks all main and sub OAM slots as available.
     */
    void resetOamSlots()
    {
        oamUsedMain.fill(false);
        oamUsedSub.fill(false);
    }
};

/**
 * @brief Retrieves or creates the UIContext stored in registry.ctx().
 * @param registry Active EnTT registry.
 * @return Reference to the UIContext instance.
 */
UIContext& getOrCreateUIContext(entt::registry& registry);

/**
 * @brief Loads a UI screen from an in-memory FlatBuffers UIScreenDef table.
 * @param registry Active EnTT registry.
 * @param screenName Logical name used to reference the screen.
 * @param def Pointer to the verified FlatBuffers UIScreenDef root.
 * @return True if the screen built a valid root widget.
 */
bool loadUIScreenFromDef(entt::registry& registry, const std::string& screenName, const Types::UIScreenDef* def);

/**
 * @brief Loads and verifies a compiled FlatBuffers UI screen binary from disk.
 * @param registry Active EnTT registry.
 * @param screenName Logical name used to reference the screen.
 * @param binPath Full path to the compiled .bin screen file.
 * @return True if loaded and verified successfully.
 */
bool loadUIScreen(entt::registry& registry, const std::string& screenName, const std::string& binPath);

/**
 * @brief Unloads a single UI screen and releases its hardware VRAM and RAM resources.
 * @param registry Active EnTT registry.
 * @param screenName Logical name of the screen to unload.
 */
void unloadUIScreen(entt::registry& registry, const std::string& screenName);

/**
 * @brief Unloads all loaded UI screens and resets OAM allocation counters.
 * @param registry Active EnTT registry.
 */
void unloadAllUIScreens(entt::registry& registry);

/**
 * @brief Shows a loaded UI screen (immediately or deferred to the next uiSystem tick).
 * @param registry Active EnTT registry.
 * @param screenName Logical name of the screen to show.
 * @param deferred If true, queues the transition for the next uiSystem call.
 */
void showUIScreen(entt::registry& registry, const std::string& screenName, bool deferred = false);

/**
 * @brief Hides a loaded UI screen and disables its hardware BGs and OAM sprites.
 * @param registry Active EnTT registry.
 * @param screenName Logical name of the screen to hide.
 * @param deferred If true, queues the transition for the next uiSystem call.
 */
void hideUIScreen(entt::registry& registry, const std::string& screenName, bool deferred = false);

/**
 * @brief Finds a widget by screen name and widget ID.
 * @param registry Active EnTT registry.
 * @param screenName Logical name of the loaded screen.
 * @param widgetId Identifier of the widget to locate.
 * @return Pointer to the UIWidget, or nullptr if not found.
 */
UIWidget* findUIWidget(entt::registry& registry, const std::string& screenName, const std::string& widgetId);

/**
 * @brief Returns the UIWidgetTree for a loaded screen.
 * @param registry Active EnTT registry.
 * @param screenName Logical name of the loaded screen.
 * @return Pointer to the UIWidgetTree, or nullptr if not loaded.
 */
UIWidgetTree* getUIScreenTree(entt::registry& registry, const std::string& screenName);

/**
 * @brief Marks key bits as consumed so downstream systems ignore them this frame.
 * @param registry Active EnTT registry.
 * @param keyMask Bitmask of NDS key flags to consume.
 */
void consumeUIKeys(entt::registry& registry, uint32_t keyMask);

/**
 * @brief Clears the sub or main screen text bitmap buffer.
 * @param registry Active EnTT registry.
 * @param subScreen True to clear sub screen text, false for main screen.
 */
void clearUIText(entt::registry& registry, bool subScreen = true);

/**
 * @brief Triggers a timed, skippable alert message on a UIList widget.
 * @param list Target UIList widget.
 * @param message Alert text to display.
 * @param durationFrames Alert duration in frames (default 120 = 2 seconds at 60fps).
 */
void showUIListAlert(UIList& list, etl::string_view message, int durationFrames = 120);

/**
 * @brief Switches all palette-copying UISprites on a screen to primary (0) or alternate (1) palette.
 * @param registry Active EnTT registry.
 * @param screenName Logical name of the loaded screen.
 * @param paletteVariant Palette index (0 = primary, 1 = alternate).
 */
void setUIScreenSpritePalette(entt::registry& registry, const std::string& screenName, int paletteVariant);

/**
 * @brief Replaces the sprite items in a UISpriteGroup widget and optionally plays a focus shake.
 * @param registry Active EnTT registry.
 * @param screenName Logical name of the loaded screen.
 * @param widgetId Identifier of the UISpriteGroup widget.
 * @param items Span of sprite group items to load.
 * @param animateFocus If true, plays a horizontal focus-shake animation.
 */
void setUISpriteGroupItems(entt::registry& registry,
                           const std::string& screenName,
                           const std::string& widgetId,
                           etl::span<const UISpriteGroupItem> items,
                           bool animateFocus = true);

/**
 * @brief Clears all sprites and VRAM slots belonging to a UISpriteGroup widget.
 * @param registry Active EnTT registry.
 * @param screenName Logical name of the loaded screen.
 * @param widgetId Identifier of the UISpriteGroup widget.
 */
void clearUISpriteGroup(entt::registry& registry, const std::string& screenName, const std::string& widgetId);

/**
 * @brief Asynchronously preloads a list of UISpriteGroup graphic base paths into main RAM on a background task.
 *
 * Only paths not already present in the UISpriteGroup RAM cache are queued. Safe to call while
 * animations (such as a dialogue box slide-in) are playing; VRAM/OAM is never touched by the worker.
 *
 * @param paths Span of base graphic paths (without .img.bin / .pal.bin suffix) to preload.
 */
void preloadUISpriteGroupAssets(etl::span<const etl::string_view> paths);

/**
 * @brief Returns true if no UISpriteGroup preload task is running, or the active task has finished.
 * @return True when ready to commit via finishUISpriteGroupPreload().
 */
bool isUISpriteGroupPreloadDone();

/**
 * @brief Joins any active UISpriteGroup preload task and commits its loaded buffers into the RAM cache.
 */
void finishUISpriteGroupPreload();

/**
 * @brief ECS UI system: applies deferred VBlank screen switches, ticks UIAnimators, and draws visible screens.
 * @param registry Active EnTT registry.
 */
void uiSystem(entt::registry& registry);
