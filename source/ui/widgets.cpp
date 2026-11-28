/**
 * @file    widgets.cpp
 * @brief   Widget drawing
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#include "components_generated.h"
#include "types/uiTypes.hpp"
#include "ui.hpp"
#include "uiDetail.hpp"

namespace
{
/**
 * @brief Prints the horizontal indentation for a widget.
 * @param spaces Number of spaces to print.
 */
void printIndent(int spaces)
{
    for (int i = 0; i < spaces; i++)
    {
        printf(" ");
    }
}
} // namespace

void UIWidget::onDraw(entt::registry& registry, UIRoot& widget)
{
    (void)registry;
    (void)widget;
}

void UIWidget::onDraw(entt::registry& registry, UIButton& widget)
{
    printIndent(x_);
    printf("[Button: %s]", widget.label.data());
    printf("\n");

    auto view = registry.view<Components::Input*>();
    for (auto [entity, input] : view.each())
    {
        (void)entity;
        if ((nullptr != input) && (input->key() == 1))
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
