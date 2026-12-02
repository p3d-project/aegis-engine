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
