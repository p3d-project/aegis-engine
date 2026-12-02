/**
 * @file    ui.hpp
 * @brief   Defines UIWidget
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#pragma once
#include "types/types.hpp"
#include "types/uiTypes.hpp"
#include <entt/entt.hpp>
#include <etl/variant.h>
#include <etl/vector.h>

using UIWidgetData = etl::variant<UIEmpty, UIButton, UILabel, UIPanel>;

/**
 * @brief Base UI widget class
 */
class UIWidget
{
  public:
    // Leaf constructor
    UIWidget(int x, int y, UIWidgetData data) : x_(x), y_(y), data_(data)
    {
    }

    /**
     * @brief Attaches a child UIWidget object
     * @param child UIWidget child
     */
    UIWidget& addChild(UIWidget& child);

    /**
     * @brief Draws the UIWidget and any children
     * @param registry EnTT registry
     */
    void draw(entt::registry& registry);

  private:
    int x_, y_;
    UIWidgetData data_;
    etl::vector<UIWidget*, ae::EngineLimits::maxUIWidgetChildren> children_;

    /**
     * @brief Draw the UIWidget
     * @param registry EnTT registry
     * @param widget UIEmpty widget data
     */
    void onDraw(entt::registry& registry, UIEmpty& widget);

    /**
     * @brief Draw the UIButton
     * @param registry EnTT registry
     * @param widget UIButton widget data
     */
    void onDraw(entt::registry& registry, UIButton& widget);

    /**
     * @brief Draw the UIButton
     * @param registry EnTT registry
     * @param widget UILabel widget data
     */
    void onDraw(entt::registry& registry, UILabel& widget);

    /**
     * @brief Draw the UIButton
     * @param registry EnTT registry
     * @param widget UIPanel widget data
     */
    void onDraw(entt::registry& registry, UIPanel& widget);
};

/**
 * @brief Owns a UI's widgets in-place and keeps a pointer to its root widget.
 */
struct UIWidgetTree
{
    etl::vector<UIWidget, maxUIWidgets> widgets_;
    UIWidget* root_ = nullptr;
};

/**
 * @brief Loads the specified UI into memory without making it visible
 */
void loadUI(UIScreenId id);

/**
 * @brief Unloads the specified UI from memory
 */
void unloadUI(UIScreenId id);

/**
 * @brief Draws the specified loaded UI
 * @param registry EnTT registry
 * @param id UI to render
 */
void renderUI(entt::registry& registry, UIScreenId id);
