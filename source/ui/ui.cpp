/**
 * @file    ui.cpp
 * @brief   UI implementation, hardware screen lifecycle & FlatBuffers UIScreenDef loader
 * @author  Taha Rashid (TheBossT910 / thebosst)
 **/

#include "ui.hpp"
#include "uiDetail.hpp"
#include "utils/FlatBufferLoader.hpp"
#include <cstdio>
#include <etl/map.h>
#include <utility>

#ifdef __NDS__
#include "components/GraphicsComponent.hpp"
#include "components/TextComponent.hpp"
#include "utils/RenderUtils.hpp"
#include <nds.h>
#endif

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
        w.clearX = l->clear_x();
        w.clearY = l->clear_y();
        w.clearW = l->clear_w();
        w.clearH = l->clear_h();
        w.bold = l->bold();
        w.fontRole = l->font_role();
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
        w.altAssetPath = toView(img->alt_asset_path());
        w.width = img->width();
        w.height = img->height();
        w.subScreen = img->sub_screen();
        w.bgLayer = img->bg_layer();
        w.copyToSpritePalette = img->copy_to_sprite_palette();
        data = w;
        break;
    }
    case Types::UIWidgetKind_UISpriteDef:
    {
        const auto* sp = def->widget_as_UISpriteDef();
        UISprite w{};
        w.assetPath = toView(sp->asset_path());
        w.altPalettePath = toView(sp->alt_palette_path());
        w.spriteType = sp->sprite_type();
        w.spriteVariant = sp->sprite_variant();
        w.spriteSize = sp->sprite_size();
        w.spriteWidth = sp->sprite_width();
        w.spriteHeight = sp->sprite_height();
        w.colorFormat = sp->color_format();
        w.paletteSlot = sp->palette_slot();
        w.copyPalette = sp->copy_palette();
        w.priority = sp->priority();
        w.affineIndex = sp->affine_index();
        w.sizeDouble = sp->size_double();
        w.subScreen = sp->sub_screen();
        w.hflip = sp->hflip();
        w.vflip = sp->vflip();
        w.mosaic = sp->mosaic();
        data = w;
        break;
    }
    case Types::UIWidgetKind_UISpriteGroupDef:
    {
        const auto* sg = def->widget_as_UISpriteGroupDef();
        UISpriteGroup w{};
        w.paletteSlot = sg->palette_slot();
        w.subScreen = sg->sub_screen();
        w.maxSprites = sg->max_sprites();
        if (w.maxSprites > static_cast<int>(maxUISpriteGroupItems))
        {
            w.maxSprites = static_cast<int>(maxUISpriteGroupItems);
        }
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
        w.bold = tb->bold();
        w.fontRole = tb->font_role();
        w.clearBeforeDraw = tb->clear_before_draw();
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
        w.fontRole = lst->font_role();
        w.clearWidth = lst->clear_width();
        w.clearBeforeDraw = lst->clear_before_draw();
        w.slideAnim = lst->slide_anim();
        w.slideFromX = lst->slide_from_x();
        w.slideDurationMs = lst->slide_duration_ms();
        w.headerText = toView(lst->header_text());
        w.blinkHeader = lst->blink_header();
        w.moveSfxId = lst->move_sfx_id();
        w.selectSfxId = lst->select_sfx_id();
        w.cancelSfxId = lst->cancel_sfx_id();
        w.selectedPrefix = toView(lst->selected_prefix());
        w.unselectedPrefix = toView(lst->unselected_prefix());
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
        w.touchSfxId = ta->touch_sfx_id();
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
    case Types::UIWidgetKind_UINameEntryDef:
    {
        const auto* ne = def->widget_as_UINameEntryDef();
        UINameEntry w{};
        w.bgWidgetId = toView(ne->bg_widget_id());
        w.touchSfxId = ne->touch_sfx_id();
        w.cursorColor = ne->cursor_color();
        w.textColor = ne->text_color();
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

void applyScreenShow(UIContext& ctx, LoadedUIScreen& screen)
{
    screen.visible = true;
    screen.active = true;

#ifdef __NDS__
    if (ctx.oamSubPtr != nullptr)
    {
        // Slot 0 is the default identity affine matrix so affine_index = 0 renders cleanly.
        oamRotateScale(ctx.oamSubPtr, 0, 0, intToFixed(1, 8), intToFixed(1, 8));
        int slot = 1;
        for (const auto& t : screen.affineTransforms)
        {
            oamRotateScale(ctx.oamSubPtr, slot++, t.angle, t.sx, t.sy);
        }
    }
#endif

    for (auto& w : screen.tree.widgets_)
    {
        if (auto* img = etl::get_if<UIImage>(&w.data()))
        {
            img->loaded = false;
        }
        else if (auto* sp = etl::get_if<UISprite>(&w.data()))
        {
            sp->paletteDirty = true;
        }
        else if (auto* sg = etl::get_if<UISpriteGroup>(&w.data()))
        {
            if (!sg->items.empty())
            {
                sg->dirty = true;
            }
        }
        else if (auto* lbl = etl::get_if<UILabel>(&w.data()))
        {
            lbl->dirty = true;
        }
        else if (auto* tb = etl::get_if<UITextBox>(&w.data()))
        {
            tb->dirty = true;
        }
        else if (auto* lst = etl::get_if<UIList>(&w.data()))
        {
            lst->dirty = true;
        }
        else if (auto* ne = etl::get_if<UINameEntry>(&w.data()))
        {
            ne->dirty = true;
            ne->statusDirty = true;
            ne->cursorDirty = true;
            ne->bgDirty = true;
        }
    }
    (void)ctx;
}

void applyScreenHide(UIContext& ctx, LoadedUIScreen& screen)
{
    screen.visible = false;
    screen.active = false;
    screen.tree.animator_.cancelAll();

    for (auto& w : screen.tree.widgets_)
    {
        if (auto* img = etl::get_if<UIImage>(&w.data()))
        {
#ifdef __NDS__
            if (img->resolvedBgId >= 0)
            {
                aegis::render::hideBg(img->resolvedBgId);
            }
#endif
            img->loaded = false;
        }
        else if (auto* sp = etl::get_if<UISprite>(&w.data()))
        {
#ifdef __NDS__
            OamState* oam = sp->subScreen ? ctx.oamSubPtr : ctx.oamMainPtr;
            if (oam && sp->oamIndex >= 0)
            {
                // oamClearSprite disables both normal and affine sprites (oamSetHidden fails on affine sprites).
                oamClearSprite(oam, sp->oamIndex);
            }
#endif
        }
        else if (auto* sg = etl::get_if<UISpriteGroup>(&w.data()))
        {
#ifdef __NDS__
            OamState* oam = sg->subScreen ? ctx.oamSubPtr : ctx.oamMainPtr;
            if (oam && sg->startOamIndex >= 0 && sg->activeCount > 0)
            {
                oamClear(oam, sg->startOamIndex, sg->activeCount);
            }
            if (sg->subScreen && sg->paletteSlot >= 0 && sg->paletteSlot < 16)
            {
                dmaFillHalfWords(0, SPRITE_PALETTE_SUB + (sg->paletteSlot * 16), 16 * sizeof(u16));
            }
#endif
            sg->offsetX = 0;
            sg->offsetY = 0;
        }
        else if (auto* lst = etl::get_if<UIList>(&w.data()))
        {
            lst->slideOffsetX = 0;
            lst->slideTriggerPending = false;
            lst->slideWasMoving = false;
            lst->alertFrames = 0;
            lst->alertPrinted = false;
        }
    }

#ifdef __NDS__
    if (screen.clearTextOnHide && ctx.textSub)
    {
        ctx.textSub->clearScreen();
    }
#else
    (void)ctx;
#endif
}

void releaseScreenHardware(UIContext& ctx, LoadedUIScreen& screen)
{
    applyScreenHide(ctx, screen);

#ifdef __NDS__
    for (auto& w : screen.tree.widgets_)
    {
        if (auto* sp = etl::get_if<UISprite>(&w.data()))
        {
            OamState* oam = sp->subScreen ? ctx.oamSubPtr : ctx.oamMainPtr;
            if (oam && sp->gfx != nullptr)
            {
                oamFreeGfx(oam, sp->gfx);
                sp->gfx = nullptr;
            }
            if (ctx.graphics)
            {
                if (sp->asset.id > -1)
                {
                    ctx.graphics->unloadGraphic(sp->asset);
                    sp->asset = {};
                }
                if (sp->altPalAsset.id > -1)
                {
                    ctx.graphics->unloadGraphic(sp->altPalAsset);
                    sp->altPalAsset = {};
                }
            }
            sp->loaded = false;
            sp->oamIndex = -1;
        }
        else if (auto* sg = etl::get_if<UISpriteGroup>(&w.data()))
        {
            OamState* oam = sg->subScreen ? ctx.oamSubPtr : ctx.oamMainPtr;
            if (oam)
            {
                for (std::size_t i = 0; i < maxUISpriteGroupItems; ++i)
                {
                    if (sg->gfxSlots[i] != nullptr)
                    {
                        oamFreeGfx(oam, sg->gfxSlots[i]);
                        sg->gfxSlots[i] = nullptr;
                    }
                }
            }
            sg->activeCount = 0;
            sg->startOamIndex = -1;
        }
    }
#else
    (void)ctx;
#endif
}

void populateScreenMeta(LoadedUIScreen& screen, const Types::UIScreenDef* def)
{
    screen.clearTextOnHide = def->clear_text_on_hide();
    screen.affineTransforms.clear();
    if (const auto* transforms = def->affine_transforms())
    {
        for (const auto* t : *transforms)
        {
            if (t)
            {
                screen.affineTransforms.push_back(UISpriteTransform{t->angle(), t->sx(), t->sy()});
            }
        }
    }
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

    auto* uiCtx = registry.ctx().find<UIContext>();
    if (uiCtx && uiCtx->activeDrawingScreen && !uiCtx->activeDrawingScreen->visible)
    {
        return;
    }

    etl::visit([this, &registry](auto& widget) { onDraw(registry, widget); }, data_);

    if (uiCtx && uiCtx->activeDrawingScreen && !uiCtx->activeDrawingScreen->visible)
    {
        return;
    }

    for (UIWidget* child : children_)
    {
        if (uiCtx && uiCtx->activeDrawingScreen && !uiCtx->activeDrawingScreen->visible)
        {
            return;
        }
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
    if (auto existing = ctx.screens.find(screenName); existing != ctx.screens.end())
    {
        releaseScreenHardware(ctx, existing->second);
    }

    auto& screen = ctx.screens[screenName];
    screen.tree.widgets_.clear();
    populateScreenMeta(screen, def);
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
    if (auto existing = ctx.screens.find(screenName); existing != ctx.screens.end())
    {
        releaseScreenHardware(ctx, existing->second);
    }

    auto& screen = ctx.screens[screenName];
    screen.buffer = std::move(buf);
    const auto* stableDef = Types::GetUIScreenDef(screen.buffer.data());
    screen.tree.widgets_.clear();
    populateScreenMeta(screen, stableDef);
    screen.tree.root_ = buildWidgetRecursive(screen.tree, stableDef->root());
    screen.visible = false;
    screen.active = false;
    return screen.tree.root_ != nullptr;
}

void unloadUIScreen(entt::registry& registry, const std::string& screenName)
{
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        auto it = ctx->screens.find(screenName);
        if (it != ctx->screens.end())
        {
            releaseScreenHardware(*ctx, it->second);
            ctx->screens.erase(it);
        }
    }
}

void unloadAllUIScreens(entt::registry& registry)
{
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        for (auto& [name, screen] : ctx->screens)
        {
            (void)name;
            releaseScreenHardware(*ctx, screen);
        }
        ctx->screens.clear();
        ctx->pendingShow.clear();
        ctx->pendingHide.clear();
#ifdef __NDS__
        ctx->nextOamIndexMain = 0;
        ctx->nextOamIndexSub = 0;
#endif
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
        applyScreenShow(ctx, it->second);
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
        applyScreenHide(ctx, it->second);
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

void consumeUIKeys(entt::registry& registry, std::uint32_t keyMask)
{
    auto& ctx = getOrCreateUIContext(registry);
    ctx.keysConsumed |= keyMask;
}

void clearUIText(entt::registry& registry, bool subScreen)
{
#ifdef __NDS__
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        TextComponent* tc = subScreen ? ctx->textSub : ctx->textMain;
        if (tc)
        {
            tc->clearScreen();
        }
    }
#else
    (void)registry;
    (void)subScreen;
#endif
}

void showUIListAlert(UIList& list, etl::string_view message, int durationFrames)
{
    list.alertText = message;
    list.alertFrames = durationFrames;
    list.alertPrinted = false;
    list.dirty = true;
}

void setUIScreenSpritePalette(entt::registry& registry, const std::string& screenName, int paletteVariant)
{
    auto* tree = getUIScreenTree(registry, screenName);
    if (!tree)
    {
        return;
    }
    for (auto& w : tree->widgets_)
    {
        if (auto* sp = etl::get_if<UISprite>(&w.data()))
        {
            if (sp->copyPalette)
            {
                sp->activePalette = paletteVariant;
                sp->paletteDirty = true;
            }
        }
    }
}

void setUISpriteGroupItems(entt::registry& registry,
                           const std::string& screenName,
                           const std::string& widgetId,
                           etl::span<const UISpriteGroupItem> items,
                           bool animateFocus)
{
    auto* tree = getUIScreenTree(registry, screenName);
    auto* w = tree ? tree->findById(widgetId) : nullptr;
    if (!w)
    {
        return;
    }
    auto* sg = etl::get_if<UISpriteGroup>(&w->data());
    if (!sg)
    {
        return;
    }

    sg->items.clear();
    const std::size_t limit = std::min<std::size_t>(items.size(), static_cast<std::size_t>(sg->maxSprites));
    for (std::size_t i = 0; i < limit && !sg->items.full(); ++i)
    {
        sg->items.push_back(items[i]);
    }
    sg->dirty = true;
    sg->clearRequested = false;

    if (animateFocus)
    {
        sg->offsetX = 0;
        auto seq = tree->animator_.sequence();
        seq.append(tree->animator_.animate(sg->offsetX).from(0).to(-3).duration(50).ease(UIEase::OutQuad));
        seq.append(tree->animator_.animate(sg->offsetX).from(-3).to(3).duration(90).ease(UIEase::InOutQuad));
        seq.append(tree->animator_.animate(sg->offsetX).from(3).to(0).duration(70).ease(UIEase::OutQuad));
        seq.start();
    }
}

void clearUISpriteGroup(entt::registry& registry, const std::string& screenName, const std::string& widgetId)
{
    auto* w = findUIWidget(registry, screenName, widgetId);
    if (!w)
    {
        return;
    }
    if (auto* sg = etl::get_if<UISpriteGroup>(&w->data()))
    {
        sg->items.clear();
        sg->clearRequested = true;
        sg->dirty = false;
    }
}

void uiSystem(entt::registry& registry)
{
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return;
    }

    ++ctx->frameCount;

    // Apply VBlank-deferred screen transitions
    for (const auto& name : ctx->pendingHide)
    {
        auto it = ctx->screens.find(name);
        if (it != ctx->screens.end())
        {
            applyScreenHide(*ctx, it->second);
        }
    }
    ctx->pendingHide.clear();

    for (const auto& name : ctx->pendingShow)
    {
        auto it = ctx->screens.find(name);
        if (it != ctx->screens.end())
        {
            applyScreenShow(*ctx, it->second);
        }
    }
    ctx->pendingShow.clear();

    for (auto& [name, screen] : ctx->screens)
    {
        (void)name;
        if (!screen.visible || screen.tree.root_ == nullptr)
        {
            continue;
        }
        ctx->activeDrawingTree = &screen.tree;
        ctx->activeDrawingScreen = &screen;
        screen.tree.animator_.update(ctx->dt);
        screen.tree.root_->draw(registry);
    }
    ctx->activeDrawingTree = nullptr;
    ctx->activeDrawingScreen = nullptr;
}
