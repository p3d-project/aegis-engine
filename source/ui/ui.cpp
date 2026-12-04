/**
 * @file    ui.cpp
 * @brief   UI implementation & FlatBuffers UIScreenDef loader
 * @author  Taha Rashid (TheBossT910 / thebosst)
 **/

#include "ui.hpp"
#include "uiDetail.hpp"
#include "utils/FlatBufferLoader.hpp"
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

namespace
{
etl::string_view toView(const flatbuffers::String* s)
{
    return s ? etl::string_view(s->c_str(), s->size()) : etl::string_view();
}

UIWidget* buildWidgetRecursive(UIWidgetTree& tree, const Types::UIWidgetDef* def)
{
    if (!def || tree.widgets_.full())
    {
        return nullptr;
    }

    UIWidgetData data = UIEmpty{};
    switch (def->widget_type())
    {
    case Types::UIWidgetKind_UIEmptyDef:
        data = UIEmpty{};
        break;
    case Types::UIWidgetKind_UIButtonDef:
    {
        const auto* b = def->widget_as_UIButtonDef();
        UIButton w{};
        w.length = b->length();
        w.width = b->width();
        w.label = toView(b->label());
        data = w;
        break;
    }
    case Types::UIWidgetKind_UILabelDef:
    {
        const auto* l = def->widget_as_UILabelDef();
        UILabel w{};
        w.text = toView(l->text());
        w.color = l->color();
        w.subScreen = l->sub_screen();
        data = w;
        break;
    }
    case Types::UIWidgetKind_UIPanelDef:
    {
        const auto* p = def->widget_as_UIPanelDef();
        UIPanel w{};
        w.title = toView(p->title());
        data = w;
        break;
    }
    case Types::UIWidgetKind_UIImageDef:
    {
        const auto* img = def->widget_as_UIImageDef();
        UIImage w{};
        w.assetPath = toView(img->asset_path());
        w.width = img->width();
        w.height = img->height();
        w.subScreen = img->sub_screen();
        w.bgLayer = img->bg_layer();
        data = w;
        break;
    }
    case Types::UIWidgetKind_UISpriteDef:
    {
        const auto* sp = def->widget_as_UISpriteDef();
        UISprite w{};
        w.assetPath = toView(sp->asset_path());
        w.spriteType = sp->sprite_type();
        w.spriteVariant = sp->sprite_variant();
        w.spriteSize = sp->sprite_size();
        w.colorFormat = sp->color_format();
        w.priority = sp->priority();
        w.subScreen = sp->sub_screen();
        w.hflip = sp->hflip();
        w.vflip = sp->vflip();
        data = w;
        break;
    }
    case Types::UIWidgetKind_UITextBoxDef:
    {
        const auto* tb = def->widget_as_UITextBoxDef();
        UITextBox w{};
        w.text = toView(tb->text());
        w.fontName = toView(tb->font_name());
        w.fontSize = tb->font_size();
        w.width = tb->width();
        w.height = tb->height();
        w.color = tb->color();
        w.letterSpacing = tb->letter_spacing();
        w.lineSpacing = tb->line_spacing();
        w.spaceWidth = tb->space_width();
        w.typewriter = tb->typewriter();
        w.hyphenate = tb->hyphenate();
        w.subScreen = tb->sub_screen();
        w.useAltFont = tb->use_alt_font();
        data = w;
        break;
    }
    case Types::UIWidgetKind_UIListDef:
    {
        const auto* lst = def->widget_as_UIListDef();
        UIList w{};
        w.selectedIndex = lst->selected_index();
        w.visibleCount = lst->visible_count();
        w.lineSpacing = lst->line_spacing();
        w.color = lst->color();
        w.selectedColor = lst->selected_color();
        w.subScreen = lst->sub_screen();
        if (const auto* items = lst->items())
        {
            for (flatbuffers::uoffset_t i = 0; i < items->size() && !w.items.full(); ++i)
            {
                w.items.push_back(toView(items->Get(i)));
            }
        }
        data = w;
        break;
    }
    case Types::UIWidgetKind_UIProgressBarDef:
    {
        const auto* pb = def->widget_as_UIProgressBarDef();
        UIProgressBar w{};
        w.current = pb->current();
        w.max = pb->max();
        w.width = pb->width();
        w.height = pb->height();
        w.fillColor = pb->fill_color();
        w.bgColor = pb->bg_color();
        data = w;
        break;
    }
    case Types::UIWidgetKind_UITouchAreaDef:
    {
        const auto* ta = def->widget_as_UITouchAreaDef();
        UITouchArea w{};
        w.width = ta->width();
        w.height = ta->height();
        data = w;
        break;
    }
    case Types::UIWidgetKind_UIMenuContainerDef:
    {
        const auto* mc = def->widget_as_UIMenuContainerDef();
        UIMenuContainer w{};
        w.title = toView(mc->title());
        w.active = mc->active();
        data = w;
        break;
    }
    case Types::UIWidgetKind_UIKeyboardDef:
    {
        const auto* kb = def->widget_as_UIKeyboardDef();
        UIKeyboard w{};
        w.bgPath = toView(kb->bg_path());
        w.shiftBgPath = toView(kb->shift_bg_path());
        w.capsBgPath = toView(kb->caps_bg_path());
        w.maxLength = kb->max_length();
        data = w;
        break;
    }
    default:
        data = UIEmpty{};
        break;
    }

    std::string id = def->id() ? def->id()->str() : "";
    UIWidget& node = tree.widgets_.emplace_back(def->x(), def->y(), std::move(data), std::move(id));
    node.alphaRef() = def->alpha();
    node.setVisible(def->visible());

    if (const auto* children = def->children())
    {
        for (flatbuffers::uoffset_t i = 0; i < children->size(); ++i)
        {
            if (UIWidget* child = buildWidgetRecursive(tree, children->Get(i)))
            {
                node.addChild(*child);
            }
        }
    }

    return &node;
}
} // namespace

UIWidget& UIWidget::addChild(UIWidget& child)
{
    if (!children_.full())
    {
        children_.push_back(&child);
    }
    return *this;
}

void UIWidget::draw(entt::registry& registry)
{
    if (!visible_)
    {
        return;
    }

    etl::visit([this, &registry](auto& widget) { onDraw(registry, widget); }, data_);

    for (UIWidget* child : children_)
    {
        if (child != nullptr)
        {
            child->draw(registry);
        }
    }
}

UIWidget* UIWidgetTree::findById(const std::string& widgetId)
{
    for (auto& w : widgets_)
    {
        if (w.id() == widgetId)
        {
            return &w;
        }
    }
    return nullptr;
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

UIContext& getOrCreateUIContext(entt::registry& registry)
{
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        return *ctx;
    }
    return registry.ctx().emplace<UIContext>();
}

bool loadUIScreenFromDef(entt::registry& registry, const std::string& screenName, const Types::UIScreenDef* def)
{
    if (!def || !def->root())
    {
        return false;
    }

    auto& ctx = getOrCreateUIContext(registry);
    auto& screen = ctx.screens[screenName];
    screen.tree.widgets_.clear();
    screen.tree.root_ = buildWidgetRecursive(screen.tree, def->root());
    screen.visible = false;
    screen.active = false;
    return screen.tree.root_ != nullptr;
}

bool loadUIScreen(entt::registry& registry, const std::string& screenName, const std::string& binPath)
{
    std::vector<std::uint8_t> buf;
    const auto* def = aegis::io::loadFlatBuffer<Types::UIScreenDef>(binPath, Types::VerifyUIScreenDefBuffer, buf);
    if (!def || !def->root())
    {
        return false;
    }

    auto& ctx = getOrCreateUIContext(registry);
    auto& screen = ctx.screens[screenName];
    screen.buffer = std::move(buf);
    const auto* stableDef = Types::GetUIScreenDef(screen.buffer.data());
    screen.tree.widgets_.clear();
    screen.tree.root_ = buildWidgetRecursive(screen.tree, stableDef->root());
    screen.visible = false;
    screen.active = false;
    return screen.tree.root_ != nullptr;
}

void unloadUIScreen(entt::registry& registry, const std::string& screenName)
{
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        ctx->screens.erase(screenName);
    }
}

void unloadAllUIScreens(entt::registry& registry)
{
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        ctx->screens.clear();
        ctx->pendingShow.clear();
        ctx->pendingHide.clear();
    }
}

void showUIScreen(entt::registry& registry, const std::string& screenName, bool deferred)
{
    auto& ctx = getOrCreateUIContext(registry);
    if (deferred)
    {
        ctx.pendingShow.push_back(screenName);
        return;
    }
    auto it = ctx.screens.find(screenName);
    if (it != ctx.screens.end())
    {
        it->second.visible = true;
        it->second.active = true;
    }
}

void hideUIScreen(entt::registry& registry, const std::string& screenName, bool deferred)
{
    auto& ctx = getOrCreateUIContext(registry);
    if (deferred)
    {
        ctx.pendingHide.push_back(screenName);
        return;
    }
    auto it = ctx.screens.find(screenName);
    if (it != ctx.screens.end())
    {
        it->second.visible = false;
        it->second.active = false;
    }
}

UIWidget* findUIWidget(entt::registry& registry, const std::string& screenName, const std::string& widgetId)
{
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return nullptr;
    }
    auto it = ctx->screens.find(screenName);
    if (it == ctx->screens.end())
    {
        return nullptr;
    }
    return it->second.tree.findById(widgetId);
}

UIWidgetTree* getUIScreenTree(entt::registry& registry, const std::string& screenName)
{
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return nullptr;
    }
    auto it = ctx->screens.find(screenName);
    return (it != ctx->screens.end()) ? &it->second.tree : nullptr;
}

void uiSystem(entt::registry& registry)
{
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return;
    }

    // Apply VBlank-deferred screen transitions
    for (const auto& name : ctx->pendingHide)
    {
        auto it = ctx->screens.find(name);
        if (it != ctx->screens.end())
        {
            it->second.visible = false;
            it->second.active = false;
        }
    }
    ctx->pendingHide.clear();

    for (const auto& name : ctx->pendingShow)
    {
        auto it = ctx->screens.find(name);
        if (it != ctx->screens.end())
        {
            it->second.visible = true;
            it->second.active = true;
        }
    }
    ctx->pendingShow.clear();

    for (auto& [name, screen] : ctx->screens)
    {
        if (!screen.visible || screen.tree.root_ == nullptr)
        {
            continue;
        }
        screen.tree.animator_.update(ctx->dt);
        screen.tree.root_->draw(registry);
    }
}
