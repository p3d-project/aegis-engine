/**
 * @file    widgets.cpp
 * @brief   Widget drawing
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#include "components_generated.h"
#include "types/uiTypes.hpp"
#include "ui.hpp"
#include "uiDetail.hpp"
#include <nds.h>

namespace
{
/**
 * @brief Prints the horizontal indentation for a widget.
 * @param spaces Number of spaces to print.
 */
void printIndent(int spaces)
{
    if (spaces > 0)
    {
        printf("%*s", spaces, "");
    }
}
} // namespace

void UIWidget::onDraw(entt::registry& registry, UIEmpty& widget)
{
    (void)registry;
    (void)widget;
}

void UIWidget::onDraw(entt::registry& registry, UIButton& widget)
{
    printIndent(x_);
    printf("[Button: %s]", widget.label.data());
    printf("\n");

    for (auto [entity, input] : registry.view<Components::Input*>().each())
    {
        (void)entity;
        if (input != nullptr && (input->key() & KEY_A) != 0)
        {
            widget.onClick();
        }
    }
}

void UIWidget::onDraw(entt::registry& registry, UILabel& widget)
{
    (void)registry;
    printIndent(x_);
    printf("[Label: %s]\n", widget.text.data());
}

void UIWidget::onDraw(entt::registry& registry, UIPanel& widget)
{
    (void)registry;
    printIndent(x_);
    printf("[Panel: %s]\n", widget.title.data());
}

void UIWidget::onDraw(entt::registry& registry, UIImage& widget)
{
    (void)registry;
    printIndent(x_);
    printf("[Image: %s (%dx%d)]\n", widget.assetPath.data(), widget.width, widget.height);
}

void UIWidget::onDraw(entt::registry& registry, UISprite& widget)
{
    (void)registry;
    printIndent(x_);
    printf("[Sprite: %s (type=%d var=%d)]\n", widget.assetPath.data(), widget.spriteType, widget.spriteVariant);
}

void UIWidget::onDraw(entt::registry& registry, UITextBox& widget)
{
    (void)registry;
    printIndent(x_);
    printf("[TextBox: %s]\n", widget.text.data());
}

void UIWidget::onDraw(entt::registry& registry, UIList& widget)
{
    printIndent(x_);
    printf("[List (%zu items, sel=%d)]\n", widget.items.size(), widget.selectedIndex);

    for (auto [entity, input] : registry.view<Components::Input*>().each())
    {
        (void)entity;
        if (input == nullptr)
        {
            continue;
        }
        const uint32_t keys = input->key();
        if ((keys & KEY_DOWN) != 0 && !widget.items.empty())
        {
            widget.selectedIndex = (widget.selectedIndex + 1) % static_cast<int>(widget.items.size());
        }
        else if ((keys & KEY_UP) != 0 && !widget.items.empty())
        {
            widget.selectedIndex = (widget.selectedIndex - 1 + static_cast<int>(widget.items.size())) %
                                   static_cast<int>(widget.items.size());
        }
        else if ((keys & KEY_A) != 0 && widget.onSelect.is_valid())
        {
            widget.onSelect(widget.selectedIndex);
        }
        else if ((keys & KEY_B) != 0 && widget.onCancel.is_valid())
        {
            widget.onCancel();
        }
    }
}

void UIWidget::onDraw(entt::registry& registry, UIProgressBar& widget)
{
    (void)registry;
    printIndent(x_);
    printf("[ProgressBar: %d/%d]\n", widget.current, widget.max);
}

void UIWidget::onDraw(entt::registry& registry, UITouchArea& widget)
{
    (void)registry;
    if (!widget.onTouch.is_valid())
    {
        return;
    }

    if ((keysDown() & KEY_TOUCH) != 0)
    {
        touchPosition touch{};
        touchRead(&touch);
        if (touch.px >= x_ && touch.px < x_ + widget.width && touch.py >= y_ && touch.py < y_ + widget.height)
        {
            widget.onTouch(touch.px, touch.py);
        }
    }
}

void UIWidget::onDraw(entt::registry& registry, UIMenuContainer& widget)
{
    printIndent(x_);
    printf("[Menu: %s (%s)]\n", widget.title.data(), widget.active ? "active" : "inactive");

    if (!widget.active || !widget.onCancel.is_valid())
    {
        return;
    }

    for (auto [entity, input] : registry.view<Components::Input*>().each())
    {
        (void)entity;
        if (input != nullptr && (input->key() & KEY_B) != 0)
        {
            widget.onCancel();
        }
    }
}
