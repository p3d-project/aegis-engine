/**
 * @file    ui.cpp
 * @brief   UI implementation
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#include "ui.hpp"

/**
 * @brief Helper function to print text indents
 */
inline void printIndent(int spaces)
{
    for (int i = 0; i < spaces; i++)
    {
        printf(" ");
    }
}

UIWidget& UIWidget::addChild(UIWidget& child)
{
    children_.push_back(&child);
    return *this;
}

void UIWidget::draw(entt::registry& registry)
{
    // Draws the appropriate UIWidgetData
    etl::visit([this, &registry](auto& widget) { onDraw(registry, widget); }, data_);

    for (UIWidget* child : children_)
    {
        if (child != nullptr)
        {
            child->draw(registry);
        }
    }
}

void UIWidget::onDraw(entt::registry& registry, UIButton& widget)
{
    printIndent(x_);
    printf("[Button: %s]", widget.label_.c_str());
    printf("\n");

    auto view = registry.view<Components::Input>();
    for (auto [entity, input] : view.each())
    {
        (void)entity;
        if (input.key() == 1)
        {
            widget.onClick_();
        }
    }
}

void UIWidget::onDraw(entt::registry& registry, UILabel& widget)
{
    (void)registry;
    printIndent(x_);
    printf("[Label: %s]\n", widget.text_.c_str());
}

void UIWidget::onDraw(entt::registry& registry, UIPanel& widget)
{
    (void)registry;
    printIndent(x_);
    printf("[Panel: %s]\n", widget.title_.c_str());
}

void ui(entt::registry& registry)
{
    UIWidget title(2, 0, UILabel("AEGIS Engine"));
    UIWidget startStatus(4, 0, UILabel("Ready"));
    UIWidget start(
        2,
        1,
        UIButton(1, 12, "Start", etl::delegate<void()>::create(+[]() { printf("  [action: start clicked]\n"); })));
    UIWidget panel(0, 0, UIPanel("Main Menu"));
    UIWidget quit(
        0, 2, UIButton(1, 12, "Quit", etl::delegate<void()>::create(+[]() { printf("  [action: quit clicked]\n"); })));
    UIWidget uiExample(0, 0, UIRoot());

    uiExample.addChild(panel.addChild(title).addChild(start.addChild(startStatus))).addChild(quit);

    uiExample.draw(registry);
}
