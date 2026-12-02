/**
 * @file    ui.cpp
 * @brief   UI implementation
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#include "ui.hpp"
#include "uiDetail.hpp"
#include <etl/map.h>
#include <stdexcept>

namespace ui_detail
{
etl::map<UIId, LoadedUI, maxLoadedUIs> loadedUIs;

LoadedUI createUI(UIId id)
{
    switch (id)
    {
    case UIId::MainMenu:
    {
        return createMainMenuUI();
    }
    default:
    {
        printf("Unknown UI identifier");
        break;
    }
    }
    return LoadedUI{};
}

UIWidget& addWidget(LoadedUI& ui, int x, int y, UIWidgetData data)
{
    ui.widgets_.push_back(std::make_unique<UIWidget>(x, y, std::move(data)));
    return *ui.widgets_.back();
}
} // namespace ui_detail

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

void loadUI(UIId id)
{
    if (!ui_detail::loadedUIs.contains(id))
    {
        ui_detail::loadedUIs.emplace(id, ui_detail::createUI(id));
    }
}

void unloadUI(UIId id)
{
    ui_detail::loadedUIs.erase(id);
}

void renderUI(entt::registry& registry, UIId id)
{
    const auto loadedUI = ui_detail::loadedUIs.find(id);
    if (loadedUI == ui_detail::loadedUIs.end())
    {
        printf("Cannot render a UI that has not been loaded");
        return;
    }

    loadedUI->second.root_->draw(registry);
}
