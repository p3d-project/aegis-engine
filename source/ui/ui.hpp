/**
 * @file    ui.hpp
 * @brief   Defines UIWidget, UIWidgetTree, UIContext, and data-driven UI lifecycle
 * @author  Taha Rashid (TheBossT910 / thebosst)
 **/

#pragma once
#include "types/types.hpp"
#include "types/uiTypes.hpp"
#include "uiAnimation/UIAnimator.hpp"
#include "uiTypes_generated.h"
#include <array>
#include <cstdint>
#include <entt/entt.hpp>
#include <etl/span.h>
#include <etl/variant.h>
#include <etl/vector.h>
#include <string>
#include <unordered_map>
#include <vector>

#ifdef __NDS__
#include <nds.h>
class GraphicsComponent;
class TextComponent;
#endif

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
                                  UIMenuContainer,
                                  UIKeyboard,
                                  UISpriteGroup,
                                  UINameEntry>;

/**
 * @brief Base UI widget class
 */
class UIWidget
{
  public:
    UIWidget(int x, int y, UIWidgetData data, std::string id = "")
        : x_(x), y_(y), id_(std::move(id)), data_(std::move(data))
    {
    }

    UIWidget& addChild(UIWidget& child);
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
    void onDraw(entt::registry& registry, UIMenuContainer& widget);
    void onDraw(entt::registry& registry, UIKeyboard& widget);
    void onDraw(entt::registry& registry, UISpriteGroup& widget);
    void onDraw(entt::registry& registry, UINameEntry& widget);
};

/**
 * @brief Owns a UI's widgets in-place, keeps a pointer to its root widget, and drives UI animations.
 */
struct UIWidgetTree
{
    etl::vector<UIWidget, maxUIWidgets> widgets_;
    UIWidget* root_ = nullptr;
    UIAnimator animator_;

    UIWidget* findById(const std::string& widgetId);
};

/**
 * @brief A single data-driven UI screen loaded into UIContext.
 */
struct LoadedUIScreen
{
    std::vector<std::uint8_t> buffer;
    UIWidgetTree tree;
    bool visible = false;
    bool active = false;
    bool clearTextOnHide = true;
    std::vector<UISpriteTransform> affineTransforms;
};

/**
 * @brief ECS context (stored in registry.ctx()) owning hardware UI bindings and data-driven screens.
 */
struct UIContext
{
    std::unordered_map<std::string, LoadedUIScreen> screens;
    std::vector<std::string> pendingShow;
    std::vector<std::string> pendingHide;

    std::uint32_t keysDown = 0;
    std::uint32_t keysHeld = 0;
    std::uint32_t keysConsumed = 0;
    std::uint32_t frameCount = 0;
    ae::q20_12_t dt = ae::q20_12_t{0};

    std::array<int, 2> bgMain = {-1, -1};
    std::array<int, 3> bgSub = {-1, -1, -1};
    UIWidgetTree* activeDrawingTree = nullptr;
    LoadedUIScreen* activeDrawingScreen = nullptr;

#ifdef __NDS__
    OamState* oamMainPtr = nullptr;
    OamState* oamSubPtr = nullptr;
    GraphicsComponent* graphics = nullptr;
    TextComponent* textMain = nullptr;
    TextComponent* textSub = nullptr;
    TextComponent* textSubAlt = nullptr;
    TextComponent* textSubOptions = nullptr;
    uint16_t* textSubVideoBuffer = nullptr;
    int nextOamIndexMain = 0;
    int nextOamIndexSub = 0;
#endif
};

// Legacy enum-keyed UI helpers (retained for standalone demo compatibility)
void loadUI(UIScreenId id);
void unloadUI(UIScreenId id);
void renderUI(entt::registry& registry, UIScreenId id);
void updateUI(UIScreenId id, ae::q20_12_t dt);

// Data-driven FlatBuffers UI screen lifecycle (ECS pattern: state in registry.ctx())
UIContext& getOrCreateUIContext(entt::registry& registry);
bool loadUIScreenFromDef(entt::registry& registry, const std::string& screenName, const Types::UIScreenDef* def);
bool loadUIScreen(entt::registry& registry, const std::string& screenName, const std::string& binPath);
void unloadUIScreen(entt::registry& registry, const std::string& screenName);
void unloadAllUIScreens(entt::registry& registry);
void showUIScreen(entt::registry& registry, const std::string& screenName, bool deferred = false);
void hideUIScreen(entt::registry& registry, const std::string& screenName, bool deferred = false);
UIWidget* findUIWidget(entt::registry& registry, const std::string& screenName, const std::string& widgetId);
UIWidgetTree* getUIScreenTree(entt::registry& registry, const std::string& screenName);

// Input consumption & hardware UI helpers
void consumeUIKeys(entt::registry& registry, std::uint32_t keyMask);
void clearUIText(entt::registry& registry, bool subScreen = true);
void showUIListAlert(UIList& list, etl::string_view message, int durationFrames = 120);
void setUIScreenSpritePalette(entt::registry& registry, const std::string& screenName, int paletteVariant);
void setUISpriteGroupItems(entt::registry& registry,
                           const std::string& screenName,
                           const std::string& widgetId,
                           etl::span<const UISpriteGroupItem> items,
                           bool animateFocus = true);
void clearUISpriteGroup(entt::registry& registry, const std::string& screenName, const std::string& widgetId);

/**
 * @brief ECS UI system: applies deferred VBlank screen switches, ticks UIAnimators, and draws visible screens.
 */
void uiSystem(entt::registry& registry);
