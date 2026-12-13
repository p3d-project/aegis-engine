/**
 * @file    UI.cpp
 * @brief   UI implementation, hardware screen lifecycle & FlatBuffers UIScreenDef loader
 * @author  Taha Rashid (TheBossT910 / thebosst)
 **/

#include "UI.hpp"
#include "utils/FlatBufferLoader.hpp"
#include <cstdint>
#include <cstdio>
#include <utility>

#ifdef __NDS__
#include "components/TextLayer.hpp"
#include "resources/GraphicLoader.hpp"
#include "systems/TextSystem.hpp"
#include "utils/RenderUtils.hpp"
#include <nds.h>
#endif

namespace
{
LoadedUIScreen* findScreen(UIContext& ctx, etl::string_view screenName)
{
    for (auto& slot : ctx.screens)
    {
        if (slot.inUse && etl::string_view(slot.name.data(), slot.name.size()) == screenName)
        {
            return &slot;
        }
    }
    return nullptr;
}

LoadedUIScreen* acquireScreenSlot(UIContext& ctx, etl::string_view screenName)
{
    if (LoadedUIScreen* existing = findScreen(ctx, screenName))
    {
        return existing;
    }
    for (auto& slot : ctx.screens)
    {
        if (!slot.inUse)
        {
            slot.inUse = true;
            slot.name.assign(screenName.data(), std::min<std::size_t>(screenName.size(), slot.name.max_size()));
            return &slot;
        }
    }
    return nullptr;
}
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
        w.focusShakePx = sg->focus_shake_px();
        w.focusShakeMs = sg->focus_shake_ms();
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
        w.width = tb->width();
        w.height = tb->height();
        w.color = tb->color();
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
        w.headerX = lst->header_x();
        w.headerY = lst->header_y();
        w.headerColor = lst->header_color();
        w.headerBlinkFrames = lst->header_blink_frames();
        w.moveSfxId = lst->move_sfx_id();
        w.selectSfxId = lst->select_sfx_id();
        w.cancelSfxId = lst->cancel_sfx_id();
        w.selectedPrefix = toView(lst->selected_prefix());
        w.unselectedPrefix = toView(lst->unselected_prefix());
        w.alertX = lst->alert_x();
        w.alertY = lst->alert_y();
        w.alertColor = lst->alert_color();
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
    case Types::UIWidgetKind_UINameEntryDef:
    {
        const auto* ne = def->widget_as_UINameEntryDef();
        UINameEntry w{};
        w.bgWidgetId = toView(ne->bg_widget_id());
        w.touchSfxId = ne->touch_sfx_id();
        w.cursorColor = ne->cursor_color();
        w.textColor = ne->text_color();
        w.promptColor = ne->prompt_color();
        if (const auto* p1 = ne->prompt_line_1())
        {
            w.promptLine1.assign(p1->c_str(), std::min<std::size_t>(p1->size(), w.promptLine1.max_size()));
        }
        if (const auto* p2 = ne->prompt_line_2())
        {
            w.promptLine2.assign(p2->c_str(), std::min<std::size_t>(p2->size(), w.promptLine2.max_size()));
        }
        if (const auto* cl = ne->confirm_label())
        {
            w.confirmLabel.assign(cl->c_str(), std::min<std::size_t>(cl->size(), w.confirmLabel.max_size()));
        }
        w.promptX = ne->prompt_x();
        w.promptY = ne->prompt_y();
        w.promptClearW = ne->prompt_clear_w();
        w.gridX = ne->grid_x();
        w.gridCharStepX = ne->char_step_x();
        w.gridRow1Y = ne->row1_y();
        w.gridRow2Y = ne->row2_y();
        w.gridClearW = ne->grid_clear_w();
        w.gridClearH = ne->grid_clear_h();
        w.cursorRow1Y = ne->cursor_row1_y();
        w.cursorRow2Y = ne->cursor_row2_y();
        w.cursorWidth = ne->cursor_width();
        w.cursorClearW = ne->cursor_clear_w();
        w.confirmX = ne->confirm_x();
        w.confirmY = ne->confirm_y();
        w.confirmClearW = ne->confirm_clear_w();
        w.confirmClearH = ne->confirm_clear_h();
        w.blinkPeriodFrames = ne->blink_period_frames();
        w.boldChars = ne->bold_chars();
#ifdef __NDS__
        w.keyboard.configure(ne->keyboard_layout());
#endif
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
                dmaFillHalfWords(0, SPRITE_PALETTE_SUB + (sg->paletteSlot * 16), 16 * sizeof(uint16_t));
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
        aegis::text::clearScreen(*ctx.textSub);
    }
#else
    (void)ctx;
#endif
}

void releaseScreenHardware(UIContext& ctx, LoadedUIScreen& screen)
{
    applyScreenHide(ctx, screen);

    for (auto& w : screen.tree.widgets_)
    {
        if (auto* sp = etl::get_if<UISprite>(&w.data()))
        {
#ifdef __NDS__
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
#endif
            if (sp->oamIndex >= 0)
            {
                ctx.releaseOamSlots(sp->subScreen, sp->oamIndex, 1);
            }
            sp->loaded = false;
            sp->oamIndex = -1;
        }
        else if (auto* sg = etl::get_if<UISpriteGroup>(&w.data()))
        {
#ifdef __NDS__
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
#endif
            if (sg->startOamIndex >= 0)
            {
                ctx.releaseOamSlots(sg->subScreen, sg->startOamIndex, sg->maxSprites);
            }
            sg->activeCount = 0;
            sg->startOamIndex = -1;
        }
    }
}

void populateScreenMeta(LoadedUIScreen& screen, const Types::UIScreenDef* def)
{
    screen.clearTextOnHide = def->clear_text_on_hide();
    screen.affineTransforms.clear();
    if (const auto* transforms = def->affine_transforms())
    {
        for (const auto* t : *transforms)
        {
            if (t && !screen.affineTransforms.full())
            {
                screen.affineTransforms.push_back(UISpriteTransform{t->angle(), t->sx(), t->sy()});
            }
        }
    }
}

LoadedUIScreen* prepareScreenSlot(UIContext& ctx, const std::string& screenName)
{
    const etl::string_view nameView(screenName.data(), screenName.size());
    if (LoadedUIScreen* existing = findScreen(ctx, nameView))
    {
        releaseScreenHardware(ctx, *existing);
    }
    return acquireScreenSlot(ctx, nameView);
}

bool buildScreenFromDef(LoadedUIScreen& screen, const Types::UIScreenDef* def)
{
    screen.tree.widgets_.clear();
    populateScreenMeta(screen, def);
    screen.tree.root_ = buildWidgetRecursive(screen.tree, def->root());
    screen.visible = false;
    screen.active = false;
    return screen.tree.root_ != nullptr;
}

void clearScreenSlot(UIContext& ctx, LoadedUIScreen& screen)
{
    releaseScreenHardware(ctx, screen);
    screen.tree.widgets_.clear();
    screen.tree.root_ = nullptr;
    screen.buffer.clear();
    screen.affineTransforms.clear();
    screen.name.clear();
    screen.inUse = false;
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
    LoadedUIScreen* screen = prepareScreenSlot(ctx, screenName);
    if (!screen)
    {
        return false;
    }

    screen->buffer.clear();
    return buildScreenFromDef(*screen, def);
}

bool loadUIScreen(entt::registry& registry, const std::string& screenName, const std::string& binPath)
{
    std::vector<uint8_t> buf;
    const auto* def = aegis::io::loadFlatBuffer<Types::UIScreenDef>(binPath, Types::VerifyUIScreenDefBuffer, buf);
    if (!def || !def->root())
    {
        return false;
    }

    auto& ctx = getOrCreateUIContext(registry);
    LoadedUIScreen* screen = prepareScreenSlot(ctx, screenName);
    if (!screen)
    {
        return false;
    }

    screen->buffer = std::move(buf);
    const auto* stableDef = Types::GetUIScreenDef(screen->buffer.data());
    return buildScreenFromDef(*screen, stableDef);
}

void unloadUIScreen(entt::registry& registry, const std::string& screenName)
{
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        if (LoadedUIScreen* screen = findScreen(*ctx, etl::string_view(screenName.data(), screenName.size())))
        {
            clearScreenSlot(*ctx, *screen);
        }
    }
}

void unloadAllUIScreens(entt::registry& registry)
{
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        for (auto& screen : ctx->screens)
        {
            if (screen.inUse)
            {
                clearScreenSlot(*ctx, screen);
            }
        }
        ctx->pendingShow.clear();
        ctx->pendingHide.clear();
#ifdef __NDS__
        ctx->resetOamSlots();
#endif
    }
}

void showUIScreen(entt::registry& registry, const std::string& screenName, bool deferred)
{
    auto& ctx = getOrCreateUIContext(registry);
    if (deferred)
    {
        if (!ctx.pendingShow.full())
        {
            etl::string<32> entry;
            entry.assign(screenName.data(), std::min<std::size_t>(screenName.size(), entry.max_size()));
            ctx.pendingShow.push_back(entry);
        }
        return;
    }
    if (LoadedUIScreen* screen = findScreen(ctx, etl::string_view(screenName.data(), screenName.size())))
    {
        applyScreenShow(ctx, *screen);
    }
}

void hideUIScreen(entt::registry& registry, const std::string& screenName, bool deferred)
{
    auto& ctx = getOrCreateUIContext(registry);
    if (deferred)
    {
        if (!ctx.pendingHide.full())
        {
            etl::string<32> entry;
            entry.assign(screenName.data(), std::min<std::size_t>(screenName.size(), entry.max_size()));
            ctx.pendingHide.push_back(entry);
        }
        return;
    }
    if (LoadedUIScreen* screen = findScreen(ctx, etl::string_view(screenName.data(), screenName.size())))
    {
        applyScreenHide(ctx, *screen);
    }
}

UIWidget* findUIWidget(entt::registry& registry, const std::string& screenName, const std::string& widgetId)
{
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return nullptr;
    }
    LoadedUIScreen* screen = findScreen(*ctx, etl::string_view(screenName.data(), screenName.size()));
    if (!screen)
    {
        return nullptr;
    }
    return screen->tree.findById(widgetId);
}

UIWidgetTree* getUIScreenTree(entt::registry& registry, const std::string& screenName)
{
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return nullptr;
    }
    LoadedUIScreen* screen = findScreen(*ctx, etl::string_view(screenName.data(), screenName.size()));
    return screen ? &screen->tree : nullptr;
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
        aegis::components::TextLayer* tc = subScreen ? ctx->textSub : ctx->textMain;
        if (tc)
        {
            aegis::text::clearScreen(*tc);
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

    if (animateFocus && sg->focusShakePx != 0 && sg->focusShakeMs > 0)
    {
        const int px = sg->focusShakePx;
        const int totalMs = sg->focusShakeMs;
        const int d1 = (totalMs * 5) / 21;
        const int d2 = (totalMs * 9) / 21;
        const int d3 = totalMs - d1 - d2;
        sg->offsetX = 0;
        auto seq = tree->animator_.sequence();
        seq.append(tree->animator_.animate(sg->offsetX).from(0).to(-px).duration(d1).ease(UIEase::OUT_QUAD));
        seq.append(tree->animator_.animate(sg->offsetX).from(-px).to(px).duration(d2).ease(UIEase::IN_OUT_QUAD));
        seq.append(tree->animator_.animate(sg->offsetX).from(px).to(0).duration(d3).ease(UIEase::OUT_QUAD));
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
        if (LoadedUIScreen* screen = findScreen(*ctx, etl::string_view(name.data(), name.size())))
        {
            applyScreenHide(*ctx, *screen);
        }
    }
    ctx->pendingHide.clear();

    for (const auto& name : ctx->pendingShow)
    {
        if (LoadedUIScreen* screen = findScreen(*ctx, etl::string_view(name.data(), name.size())))
        {
            applyScreenShow(*ctx, *screen);
        }
    }
    ctx->pendingShow.clear();

    for (auto& screen : ctx->screens)
    {
        if (!screen.inUse || !screen.visible || screen.tree.root_ == nullptr)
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
