/**
 * @file    ui.cpp
 * @brief   UI implementation
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#include "ui.hpp"
#include "uiDetail.hpp"
#include <cstdio>
#include <etl/map.h>
#include <utility>

namespace ui_detail
{
etl::map<UIScreenId, UIWidgetTree, maxLoadedUIs> loadedUIs;

bool createUI(UIScreenId id, UIWidgetTree& ui)
{
    switch (id)
    {
    case UIScreenId::MainMenu:
    {
        createMainMenuUI(ui);
        return true;
    }
    default:
    {
        printf("Unknown UI identifier");
        return false;
    }
    }
}

UIWidget& addWidget(UIWidgetTree& ui, int x, int y, UIWidgetData data)
{
    return ui.widgets_.emplace_back(x, y, std::move(data));
}
} // namespace ui_detail

UIWidget& UIWidget::addChild(UIWidget& child)
{
    children_.push_back(&child);
    return *this;
}

void UIWidget::draw(entt::registry& registry)
{
    if (!visible_)
    {
        return;
    }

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

void loadUI(UIScreenId id)
{
    if (!ui_detail::loadedUIs.contains(id) && !ui_detail::loadedUIs.full())
    {
        auto [it, inserted] = ui_detail::loadedUIs.emplace(id, UIWidgetTree{});
        if (inserted && !ui_detail::createUI(id, it->second))
        {
            ui_detail::loadedUIs.erase(it);
        }
    }
}

void unloadUI(UIScreenId id)
{
    ui_detail::loadedUIs.erase(id);
}

void renderUI(entt::registry& registry, UIScreenId id)
{
    const auto loadedUI = ui_detail::loadedUIs.find(id);
    if (loadedUI == ui_detail::loadedUIs.end() || loadedUI->second.root_ == nullptr)
    {
        printf("Cannot render a UI that has not been loaded");
        return;
    }

    loadedUI->second.root_->draw(registry);
}

void updateUI(UIScreenId id, ae::q20_12_t dt)
{
    const auto loadedUI = ui_detail::loadedUIs.find(id);
    if (loadedUI == ui_detail::loadedUIs.end())
    {
        return;
    }

    loadedUI->second.animator_.update(dt);
}
