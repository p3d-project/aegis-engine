/**
 * @file    ui.hpp
 * @brief   Defines UIWidget
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#pragma once
#include "types/types.hpp"
#include "types/uiTypes.hpp"
#include "uiAnimation/UIAnimator.hpp"
#include <entt/entt.hpp>
#include <etl/variant.h>
#include <etl/vector.h>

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
                                  UIMenuContainer>;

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

    /**
     * @brief Accessors for UIAnimator property tweening
     */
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

    UIWidgetData& data()
    {
        return data_;
    }

  private:
    int x_, y_;
    int alpha_ = 31;
    bool visible_ = true;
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
    void onDraw(entt::registry& registry, UIImage& widget);
    void onDraw(entt::registry& registry, UISprite& widget);
    void onDraw(entt::registry& registry, UITextBox& widget);
    void onDraw(entt::registry& registry, UIList& widget);
    void onDraw(entt::registry& registry, UIProgressBar& widget);
    void onDraw(entt::registry& registry, UITouchArea& widget);
    void onDraw(entt::registry& registry, UIMenuContainer& widget);
};

/**
 * @brief Owns a UI's widgets in-place, keeps a pointer to its root widget, and drives UI animations.
 */
struct UIWidgetTree
{
    etl::vector<UIWidget, maxUIWidgets> widgets_;
    UIWidget* root_ = nullptr;
    UIAnimator animator_;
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

/**
 * @brief Advances active UI animations for the specified loaded UI
 * @param id UI to update
 * @param dt Delta time in seconds (Q20.12)
 */
void updateUI(UIScreenId id, ae::q20_12_t dt);
