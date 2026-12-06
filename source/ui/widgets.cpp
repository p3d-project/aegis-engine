/**
 * @file    widgets.cpp
 * @brief   Hardware-backed NDS 2D BG/OAM/TextComponent widget rendering + host test support
 * @author  Taha Rashid (TheBossT910 / thebosst)
 **/

#include "components_generated.h"
#include "types/uiTypes.hpp"
#include "ui.hpp"
#include "uiDetail.hpp"
#include <algorithm>
#include <cstdio>
#include <string>

#ifdef __NDS__
#include "components/GraphicsComponent.hpp"
#include "components/TextComponent.hpp"
#include "core/keyboard.hpp"
#include "systems/AudioSystem.hpp"
#include "utils/RenderUtils.hpp"
#include "utils/TextUtils.hpp"
#include <nds.h>
#endif

namespace
{
std::uint32_t readInputKeys(entt::registry& registry)
{
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        const std::uint32_t filtered = ctx->keysDown & ~ctx->keysConsumed;
        if (filtered != 0)
        {
            return filtered;
        }
    }

    std::uint32_t keys = 0;
    for (auto [entity, input] : registry.view<Components::Input*>().each())
    {
        (void)entity;
        if (input != nullptr)
        {
            keys |= input->key();
        }
    }
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        keys &= ~ctx->keysConsumed;
    }
    return keys;
}

#ifdef __NDS__
constexpr std::uint32_t kKeyA = KEY_A;
constexpr std::uint32_t kKeyB = KEY_B;
constexpr std::uint32_t kKeyUp = KEY_UP;
constexpr std::uint32_t kKeyDown = KEY_DOWN;
constexpr std::uint32_t kKeyL = KEY_L;
constexpr std::uint32_t kKeyR = KEY_R;
constexpr std::uint32_t kKeyTouch = KEY_TOUCH;

TextComponent* resolveTextComponent(UIContext& ctx, bool subScreen, int fontRole, bool useAltFont = false)
{
    if (!subScreen)
    {
        return ctx.textMain;
    }
    if (fontRole == 2 && ctx.textSubOptions)
    {
        return ctx.textSubOptions;
    }
    if ((fontRole == 1 || useAltFont) && ctx.textSubAlt)
    {
        return ctx.textSubAlt;
    }
    return ctx.textSub;
}

SpriteSize resolveSpriteSize(int w, int h, int fallbackSquare)
{
    if (w <= 0 || h <= 0)
    {
        w = fallbackSquare;
        h = fallbackSquare;
    }
    if (w == 16 && h == 16)
        return SpriteSize_16x16;
    if (w == 32 && h == 16)
        return SpriteSize_32x16;
    if (w == 16 && h == 32)
        return SpriteSize_16x32;
    if (w == 32 && h == 32)
        return SpriteSize_32x32;
    if (w == 64 && h == 32)
        return SpriteSize_64x32;
    if (w == 32 && h == 64)
        return SpriteSize_32x64;
    if (w == 64 && h == 64)
        return SpriteSize_64x64;
    if (w == 8 && h == 8)
        return SpriteSize_8x8;
    if (w == 16 && h == 8)
        return SpriteSize_16x8;
    if (w == 8 && h == 16)
        return SpriteSize_8x16;
    return SpriteSize_32x32;
}

SpriteColorFormat resolveColorFormat(int colorFormat)
{
    return (colorFormat == 256) ? SpriteColorFormat_256Color : SpriteColorFormat_16Color;
}

void playWidgetSfx(int sfxId)
{
    if (sfxId >= 0)
    {
        aegis::audio::playSFX(static_cast<SFXId>(sfxId), 255, 128);
    }
}

void drawPixel8bpp(uint16_t* videoBuffer, int x, int y, int paletteValue)
{
    if (!videoBuffer || x < 0 || x >= 256 || y < 0 || y >= 192)
    {
        return;
    }
    const int wordIndex = (y * 256 + x) / 2;
    const u16 currentWord = videoBuffer[wordIndex];
    if ((x & 1) == 0)
    {
        videoBuffer[wordIndex] = static_cast<u16>((currentWord & 0xFF00) | (paletteValue & 0xFF));
    }
    else
    {
        videoBuffer[wordIndex] = static_cast<u16>((currentWord & 0x00FF) | ((paletteValue & 0xFF) << 8));
    }
}
#else
constexpr std::uint32_t kKeyA = (1u << 0);
constexpr std::uint32_t kKeyB = (1u << 1);
constexpr std::uint32_t kKeyUp = (1u << 6);
constexpr std::uint32_t kKeyDown = (1u << 7);
constexpr std::uint32_t kKeyR = (1u << 8);
constexpr std::uint32_t kKeyL = (1u << 9);

void playWidgetSfx(int)
{
}
#endif
} // namespace

void UIWidget::onDraw(entt::registry& registry, UIEmpty& widget)
{
    (void)registry;
    (void)widget;
}

void UIWidget::onDraw(entt::registry& registry, UIButton& widget)
{
    const std::uint32_t keys = readInputKeys(registry);
#ifdef __NDS__
    if (auto* ctx = registry.ctx().find<UIContext>(); ctx && ctx->textSub && !widget.label.empty())
    {
        ctx->textSub->drawText(std::string(widget.label.data(), widget.label.size()), x_, y_, TextColor::White);
    }
#endif
    if ((keys & kKeyA) != 0 && widget.onClick.is_valid())
    {
        widget.onClick();
    }
}

void UIWidget::onDraw(entt::registry& registry, UILabel& widget)
{
#ifdef __NDS__
    if (!widget.dirty)
    {
        return;
    }
    if (auto* ctx = registry.ctx().find<UIContext>())
    {
        TextComponent* tc = resolveTextComponent(*ctx, widget.subScreen, widget.fontRole);
        if (tc)
        {
            if (widget.clearW > 0 && widget.clearH > 0)
            {
                tc->clearArea(widget.clearX, widget.clearY, widget.clearW, widget.clearH);
            }
            if (!widget.text.empty())
            {
                std::string str;
                if (widget.bold)
                {
                    str = "\xFF\x02\x01";
                }
                str.append(widget.text.data(), widget.text.size());
                tc->drawText(str, x_, y_, static_cast<TextColor>(widget.color));
            }
            widget.dirty = false;
        }
    }
#else
    (void)registry;
    widget.dirty = false;
#endif
}

void UIWidget::onDraw(entt::registry& registry, UIPanel& widget)
{
    (void)registry;
    (void)widget;
}

void UIWidget::onDraw(entt::registry& registry, UIImage& widget)
{
#ifdef __NDS__
    if (widget.loaded)
    {
        return;
    }
    const etl::string_view chosenPath =
        (widget.activeVariant == 1 && !widget.altAssetPath.empty()) ? widget.altAssetPath : widget.assetPath;
    if (chosenPath.empty())
    {
        return;
    }
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx || !ctx->graphics)
    {
        return;
    }

    int bgId = -1;
    if (widget.subScreen)
    {
        if (widget.bgLayer >= 0 && widget.bgLayer < 3 && ctx->bgSub[widget.bgLayer] >= 0)
        {
            bgId = ctx->bgSub[widget.bgLayer];
        }
        else
        {
            bgId = ctx->bgSub[0];
        }
    }
    else
    {
        if (widget.bgLayer >= 0 && widget.bgLayer < 2 && ctx->bgMain[widget.bgLayer] >= 0)
        {
            bgId = ctx->bgMain[widget.bgLayer];
        }
        else
        {
            bgId = ctx->bgMain[0];
        }
    }
    if (bgId < 0)
    {
        return;
    }

    GraphicAsset asset = ctx->graphics->loadGraphic(std::string(chosenPath.data(), chosenPath.size()));
    if (asset.tiles != nullptr)
    {
        dmaCopy(asset.tiles, bgGetGfxPtr(bgId), asset.tilesLen);
        if (asset.map != nullptr && asset.mapLen > 0)
        {
            dmaFillHalfWords(0, bgGetMapPtr(bgId), 2048);
            dmaCopy(asset.map, bgGetMapPtr(bgId), asset.mapLen);
        }
        if (asset.pal != nullptr && asset.palLen > 0)
        {
            dmaCopy(asset.pal, widget.subScreen ? BG_PALETTE_SUB : BG_PALETTE, asset.palLen);
            if (widget.copyToSpritePalette)
            {
                dmaCopy(asset.pal, widget.subScreen ? SPRITE_PALETTE_SUB : SPRITE_PALETTE, asset.palLen);
            }
            // Preserve the default text palette (slots 235..255) so sub/main text stays visible
            aegis::text::loadDefaultPalette();
        }
        aegis::render::showBg(bgId);
        ctx->graphics->unloadGraphic(asset);
        widget.resolvedBgId = bgId;
        widget.loaded = true;
    }
#else
    (void)registry;
    widget.loaded = true;
#endif
}

void UIWidget::onDraw(entt::registry& registry, UISprite& widget)
{
#ifdef __NDS__
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return;
    }
    OamState* oam = widget.subScreen ? ctx->oamSubPtr : ctx->oamMainPtr;
    if (!oam)
    {
        return;
    }

    const SpriteSize sz = resolveSpriteSize(widget.spriteWidth, widget.spriteHeight, widget.spriteSize);
    const SpriteColorFormat fmt = resolveColorFormat(widget.colorFormat);

    // Lazy-load tiles/palettes & allocate OAM VRAM once per screen lifetime
    if (!widget.loaded && !widget.assetPath.empty() && ctx->graphics)
    {
        if (widget.oamIndex < 0)
        {
            widget.oamIndex = widget.subScreen ? ctx->nextOamIndexSub++ : ctx->nextOamIndexMain++;
        }
        if (widget.gfx == nullptr)
        {
            widget.gfx = oamAllocateGfx(oam, sz, fmt);
        }
        if (widget.asset.id <= -1)
        {
            widget.asset = ctx->graphics->loadGraphic(std::string(widget.assetPath.data(), widget.assetPath.size()));
        }
        if (!widget.altPalettePath.empty() && widget.altPalAsset.id <= -1)
        {
            widget.altPalAsset =
                ctx->graphics->loadGraphic(std::string(widget.altPalettePath.data(), widget.altPalettePath.size()));
        }
        if (widget.asset.tiles != nullptr && widget.gfx != nullptr)
        {
            dmaCopy(widget.asset.tiles, widget.gfx, widget.asset.tilesLen);
        }
        // Only retain RAM GraphicAsset when palette reloading is needed; otherwise free immediately.
        if (!widget.copyPalette && widget.asset.id > -1)
        {
            ctx->graphics->unloadGraphic(widget.asset);
            widget.asset = {};
        }
        widget.paletteDirty = true;
        widget.loaded = true;
    }

    if (widget.oamIndex < 0 || widget.gfx == nullptr)
    {
        return;
    }

    if (widget.copyPalette && widget.paletteDirty)
    {
        const GraphicAsset& palSrc =
            (widget.activePalette == 1 && widget.altPalAsset.pal != nullptr) ? widget.altPalAsset : widget.asset;
        if (palSrc.pal != nullptr)
        {
            u16* dstPal = widget.subScreen ? SPRITE_PALETTE_SUB : SPRITE_PALETTE;
            if (fmt == SpriteColorFormat_16Color)
            {
                dmaCopy(palSrc.pal, dstPal + (widget.paletteSlot * 16), 16 * sizeof(u16));
            }
            else
            {
                dmaCopy(palSrc.pal, dstPal, palSrc.palLen);
            }
        }
        widget.paletteDirty = false;
    }

    oamSet(oam,
           widget.oamIndex,
           x_ + widget.offsetX,
           y_ + widget.offsetY,
           widget.priority,
           widget.paletteSlot,
           sz,
           fmt,
           widget.gfx,
           widget.affineIndex,
           widget.sizeDouble,
           !visible_,
           widget.hflip,
           widget.vflip,
           widget.mosaic);
#else
    (void)registry;
    (void)widget;
#endif
}

void UIWidget::onDraw(entt::registry& registry, UISpriteGroup& widget)
{
#ifdef __NDS__
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return;
    }
    OamState* oam = widget.subScreen ? ctx->oamSubPtr : ctx->oamMainPtr;
    if (!oam)
    {
        return;
    }

    if (widget.startOamIndex < 0)
    {
        int& counter = widget.subScreen ? ctx->nextOamIndexSub : ctx->nextOamIndexMain;
        widget.startOamIndex = counter;
        counter += widget.maxSprites;
    }

    if (widget.clearRequested)
    {
        if (widget.activeCount > 0)
        {
            oamClear(oam, widget.startOamIndex, widget.activeCount);
        }
        for (int i = 0; i < widget.maxSprites && i < static_cast<int>(maxUISpriteGroupItems); ++i)
        {
            if (widget.gfxSlots[i] != nullptr)
            {
                oamFreeGfx(oam, widget.gfxSlots[i]);
                widget.gfxSlots[i] = nullptr;
            }
        }
        if (widget.subScreen && widget.paletteSlot >= 0 && widget.paletteSlot < 16)
        {
            dmaFillHalfWords(0, SPRITE_PALETTE_SUB + (widget.paletteSlot * 16), 16 * sizeof(u16));
        }
        widget.activeCount = 0;
        widget.clearRequested = false;
        return;
    }

    if (widget.dirty && ctx->graphics)
    {
        // Clear previous group sprites & free their VRAM before allocating new ones
        if (widget.activeCount > 0)
        {
            oamClear(oam, widget.startOamIndex, widget.activeCount);
        }
        for (int i = 0; i < widget.maxSprites && i < static_cast<int>(maxUISpriteGroupItems); ++i)
        {
            if (widget.gfxSlots[i] != nullptr)
            {
                oamFreeGfx(oam, widget.gfxSlots[i]);
                widget.gfxSlots[i] = nullptr;
            }
        }
        if (widget.subScreen && widget.paletteSlot >= 0 && widget.paletteSlot < 16)
        {
            dmaFillHalfWords(0, SPRITE_PALETTE_SUB + (widget.paletteSlot * 16), 16 * sizeof(u16));
        }

        int placed = 0;
        bool paletteCopied = false;
        for (std::size_t i = 0; i < widget.items.size() && placed < widget.maxSprites; ++i)
        {
            const auto& item = widget.items[i];
            if (item.assetPath.empty())
            {
                continue;
            }
            const SpriteSize sz = resolveSpriteSize(item.width, item.height, 64);
            const SpriteColorFormat fmt = resolveColorFormat(item.colorFormat);
            u16* gfx = oamAllocateGfx(oam, sz, fmt);
            if (!gfx)
            {
                continue;
            }
            GraphicAsset asset = ctx->graphics->loadGraphic(std::string(item.assetPath.data(), item.assetPath.size()));
            if (asset.tiles != nullptr)
            {
                dmaCopy(asset.tiles, gfx, asset.tilesLen);
                if (!paletteCopied && asset.pal != nullptr)
                {
                    u16* dstPal = widget.subScreen ? SPRITE_PALETTE_SUB : SPRITE_PALETTE;
                    if (fmt == SpriteColorFormat_16Color)
                    {
                        dmaCopy(asset.pal, dstPal + (widget.paletteSlot * 16), 16 * sizeof(u16));
                    }
                    else
                    {
                        dmaCopy(asset.pal, dstPal, asset.palLen);
                    }
                    paletteCopied = true;
                }
            }
            ctx->graphics->unloadGraphic(asset);

            widget.gfxSlots[placed] = gfx;
            oamSet(oam,
                   widget.startOamIndex + placed,
                   item.x + widget.offsetX,
                   item.y + widget.offsetY,
                   item.priority,
                   widget.paletteSlot,
                   sz,
                   fmt,
                   gfx,
                   -1,
                   false,
                   !visible_,
                   item.hflip,
                   item.vflip,
                   false);
            ++placed;
        }
        widget.activeCount = placed;
        widget.dirty = false;
    }
    else if (widget.activeCount > 0)
    {
        // Keep OAM positions synced with animated offsetX/offsetY
        for (int i = 0; i < widget.activeCount && i < static_cast<int>(widget.items.size()); ++i)
        {
            oamSetXY(
                oam, widget.startOamIndex + i, widget.items[i].x + widget.offsetX, widget.items[i].y + widget.offsetY);
            oamSetHidden(oam, widget.startOamIndex + i, !visible_);
        }
    }
#else
    (void)registry;
    widget.dirty = false;
    widget.clearRequested = false;
#endif
}

void UIWidget::onDraw(entt::registry& registry, UITextBox& widget)
{
#ifdef __NDS__
    if (!widget.dirty)
    {
        return;
    }
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return;
    }
    TextComponent* tc = resolveTextComponent(*ctx, widget.subScreen, widget.fontRole, widget.useAltFont);
    if (!tc)
    {
        return;
    }

    if (widget.clearBeforeDraw && widget.width > 0 && widget.height > 0)
    {
        tc->clearArea(x_, y_, widget.width, widget.height);
    }

    std::string str;
    if (widget.bold)
    {
        str = "\xFF\x02\x01";
    }
    str.append(widget.text.data(), widget.text.size());

    if (widget.typewriter)
    {
        const int maxX = (widget.width > 0) ? (x_ + widget.width) : 256;
        const int maxY = (widget.height > 0) ? (y_ + widget.height) : 0;
        tc->appearText(str, x_, y_, static_cast<TextColor>(widget.color), maxX, maxY, widget.hyphenate);
    }
    else
    {
        tc->drawText(str, x_, y_, static_cast<TextColor>(widget.color));
    }
    widget.dirty = false;
#else
    (void)registry;
    widget.dirty = false;
#endif
}

void UIWidget::onDraw(entt::registry& registry, UIList& widget)
{
    if (!widget.active)
    {
        return;
    }

    auto* ctx = registry.ctx().find<UIContext>();
    const std::uint32_t keys = readInputKeys(registry);

    // 1. Active alert handling (matches original UISystem::update: blocks menu input until expired or A/B skipped)
    if (widget.alertFrames > 0)
    {
        if (!widget.alertPrinted)
        {
#ifdef __NDS__
            if (ctx)
            {
                TextComponent* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain;
                if (alertTc)
                {
                    alertTc->clearScreen();
                    alertTc->drawText(
                        std::string(widget.alertText.data(), widget.alertText.size()), 0, 0, TextColor::White);
                }
            }
#endif
            widget.alertPrinted = true;
        }
        else if ((keys & (kKeyA | kKeyB)) != 0)
        {
            playWidgetSfx((keys & kKeyA) ? widget.selectSfxId : widget.cancelSfxId);
            widget.alertFrames = 0;
            widget.alertText = etl::string_view();
            widget.alertPrinted = false;
            widget.dirty = true;
#ifdef __NDS__
            if (ctx)
            {
                TextComponent* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain;
                if (alertTc)
                {
                    alertTc->clearScreen();
                }
            }
#endif
            if (widget.onAlertDismissed.is_valid())
            {
                widget.onAlertDismissed();
            }
            return;
        }

        if (widget.alertFrames > 0)
        {
            --widget.alertFrames;
            if (widget.alertFrames == 0)
            {
                widget.alertText = etl::string_view();
                widget.alertPrinted = false;
                widget.dirty = true;
#ifdef __NDS__
                if (ctx)
                {
                    TextComponent* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain;
                    if (alertTc)
                    {
                        alertTc->clearScreen();
                    }
                }
#endif
                if (widget.onAlertDismissed.is_valid())
                {
                    widget.onAlertDismissed();
                }
            }
        }
        return;
    }

    // 2. Selection X-slide animation tracking (matches original UIMenu: -8 -> 0 over 140ms OutBack)
    if (widget.slideAnim)
    {
        if (widget.slideTriggerPending && ctx && ctx->activeDrawingTree)
        {
            widget.slideTriggerPending = false;
            widget.slideOffsetX = widget.slideFromX;
            ctx->activeDrawingTree->animator_.animate(widget.slideOffsetX)
                .from(widget.slideFromX)
                .to(0)
                .duration(widget.slideDurationMs)
                .ease(UIEase::OutBack)
                .start();
        }
        const bool isMoving = (widget.slideOffsetX != 0);
        if (widget.slideWasMoving || isMoving)
        {
            widget.dirty = true;
        }
        widget.slideWasMoving = isMoving;
    }

    // 3. D-pad looping navigation, confirm, cancel
    const int count = static_cast<int>(widget.items.size());
    if (count > 0)
    {
        if ((keys & kKeyDown) != 0)
        {
            playWidgetSfx(widget.moveSfxId);
            widget.selectedIndex = (widget.selectedIndex + 1) % count;
            if (widget.selectedIndex < widget.scrollOffset)
            {
                widget.scrollOffset = widget.selectedIndex;
            }
            else if (widget.selectedIndex >= widget.scrollOffset + widget.visibleCount)
            {
                widget.scrollOffset = widget.selectedIndex - widget.visibleCount + 1;
            }
            if (widget.slideAnim && ctx && ctx->activeDrawingTree)
            {
                widget.slideOffsetX = widget.slideFromX;
                ctx->activeDrawingTree->animator_.animate(widget.slideOffsetX)
                    .from(widget.slideFromX)
                    .to(0)
                    .duration(widget.slideDurationMs)
                    .ease(UIEase::OutBack)
                    .start();
                widget.slideWasMoving = true;
            }
            widget.dirty = true;
            if (widget.onMove.is_valid())
            {
                widget.onMove(widget.selectedIndex);
            }
        }
        else if ((keys & kKeyUp) != 0)
        {
            playWidgetSfx(widget.moveSfxId);
            widget.selectedIndex = (widget.selectedIndex - 1 + count) % count;
            if (widget.selectedIndex < widget.scrollOffset)
            {
                widget.scrollOffset = widget.selectedIndex;
            }
            else if (widget.selectedIndex >= widget.scrollOffset + widget.visibleCount)
            {
                widget.scrollOffset = widget.selectedIndex - widget.visibleCount + 1;
            }
            if (widget.slideAnim && ctx && ctx->activeDrawingTree)
            {
                widget.slideOffsetX = widget.slideFromX;
                ctx->activeDrawingTree->animator_.animate(widget.slideOffsetX)
                    .from(widget.slideFromX)
                    .to(0)
                    .duration(widget.slideDurationMs)
                    .ease(UIEase::OutBack)
                    .start();
                widget.slideWasMoving = true;
            }
            widget.dirty = true;
            if (widget.onMove.is_valid())
            {
                widget.onMove(widget.selectedIndex);
            }
        }
        else if ((keys & kKeyA) != 0)
        {
            playWidgetSfx(widget.selectSfxId);
            widget.dirty = true;
            if (widget.onSelect.is_valid())
            {
                widget.onSelect(widget.selectedIndex);
                if (ctx && ctx->activeDrawingScreen && !ctx->activeDrawingScreen->visible)
                {
                    return;
                }
            }
        }
    }

    if ((keys & kKeyB) != 0)
    {
        if (widget.onCancel.is_valid())
        {
            playWidgetSfx(widget.cancelSfxId);
            widget.dirty = true;
            widget.onCancel();
            if (ctx && ctx->activeDrawingScreen && !ctx->activeDrawingScreen->visible)
            {
                return;
            }
        }
    }

    // If onSelect triggered an alert, draw it immediately on this frame (matches UISystem.cpp lines 143-149)
    if (widget.alertFrames > 0 && !widget.alertPrinted)
    {
#ifdef __NDS__
        if (ctx)
        {
            TextComponent* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain;
            if (alertTc)
            {
                alertTc->clearScreen();
                alertTc->drawText(
                    std::string(widget.alertText.data(), widget.alertText.size()), 0, 0, TextColor::White);
            }
        }
#endif
        widget.alertPrinted = true;
        return;
    }

#ifdef __NDS__
    // 4. Blinking header (matches UISystem.cpp lines 166-176)
    if (ctx && widget.blinkHeader && !widget.headerText.empty())
    {
        TextComponent* hdrTc = widget.subScreen ? ctx->textSub : ctx->textMain;
        if (hdrTc)
        {
            const int hdrH = hdrTc->getFontSize() + hdrTc->getLineSpacing();
            if (widget.dirty)
            {
                hdrTc->clearArea(0, 0, 256, hdrH);
            }
            if ((ctx->frameCount % 60u) < 30u)
            {
                hdrTc->drawText(
                    std::string(widget.headerText.data(), widget.headerText.size()), 0, 0, TextColor::White);
            }
            else
            {
                hdrTc->clearArea(0, 0, 256, hdrH);
            }
        }
    }

    // 5. Render visible option rows
    if (widget.dirty && ctx)
    {
        TextComponent* tc = resolveTextComponent(*ctx, widget.subScreen, widget.fontRole);
        if (tc)
        {
            if (widget.clearBeforeDraw)
            {
                const int clearH = widget.visibleCount * widget.lineSpacing + tc->getLineSpacing();
                const int clearX = widget.slideAnim ? 0 : x_;
                tc->clearArea(clearX, y_, widget.clearWidth, clearH);
            }

            const int curCount = static_cast<int>(widget.items.size());
            const int endIdx = std::min(curCount, widget.scrollOffset + widget.visibleCount);
            for (int i = widget.scrollOffset; i < endIdx; ++i)
            {
                const int row = i - widget.scrollOffset;
                const bool sel = (i == widget.selectedIndex);
                std::string line;
                if (sel && !widget.selectedPrefix.empty())
                {
                    line.append(widget.selectedPrefix.data(), widget.selectedPrefix.size());
                }
                else if (!sel && !widget.unselectedPrefix.empty())
                {
                    line.append(widget.unselectedPrefix.data(), widget.unselectedPrefix.size());
                }
                line.append(widget.items[i].data(), widget.items[i].size());
                const int drawX = sel ? (x_ + widget.slideOffsetX) : x_;
                tc->drawText(line,
                             drawX,
                             y_ + row * widget.lineSpacing,
                             static_cast<TextColor>(sel ? widget.selectedColor : widget.color));
            }
            widget.dirty = false;
        }
    }
#else
    widget.dirty = false;
#endif
}

void UIWidget::onDraw(entt::registry& registry, UIProgressBar& widget)
{
    (void)registry;
    (void)widget;
}

void UIWidget::onDraw(entt::registry& registry, UITouchArea& widget)
{
    if (!widget.onTouch.is_valid())
    {
        return;
    }

#ifdef __NDS__
    const std::uint32_t keys = readInputKeys(registry);
    if ((keys & kKeyTouch) != 0)
    {
        touchPosition touch{};
        touchRead(&touch);
        if (touch.px >= x_ && touch.px <= x_ + widget.width && touch.py >= y_ && touch.py <= y_ + widget.height)
        {
            playWidgetSfx(widget.touchSfxId);
            widget.onTouch(touch.px, touch.py);
        }
    }
#else
    (void)registry;
#endif
}

void UIWidget::onDraw(entt::registry& registry, UIMenuContainer& widget)
{
    if (!widget.active || !widget.onCancel.is_valid())
    {
        return;
    }

    const std::uint32_t keys = readInputKeys(registry);
    if ((keys & kKeyB) != 0)
    {
        widget.onCancel();
    }
}

void UIWidget::onDraw(entt::registry& registry, UIKeyboard& widget)
{
    if (!widget.active)
    {
        return;
    }

    const std::uint32_t keys = readInputKeys(registry);
#ifdef __NDS__
    if ((keys & kKeyTouch) != 0)
    {
        static OnScreenKeyboard keyboard;
        touchPosition touch{};
        touchRead(&touch);
        const int ch = keyboard.evaluateInput(&touch);
        if (ch == static_cast<int>(KEYCODES::BACKSPACE))
        {
            if (!widget.buffer.empty())
            {
                widget.buffer.pop_back();
            }
        }
        else if (ch == static_cast<int>(KEYCODES::CONFIRM))
        {
            if (widget.onSubmit.is_valid())
            {
                widget.onSubmit(etl::string_view(widget.buffer.data(), widget.buffer.size()));
            }
        }
        else if (ch >= 32 && ch < 127 && static_cast<int>(widget.buffer.size()) < widget.maxLength &&
                 !widget.buffer.full())
        {
            widget.buffer.push_back(static_cast<char>(ch));
        }
    }
#endif
    if ((keys & kKeyB) != 0 && widget.onCancel.is_valid())
    {
        widget.onCancel();
    }
}

void UIWidget::onDraw(entt::registry& registry, UINameEntry& widget)
{
    if (!widget.active)
    {
        return;
    }

    auto* ctx = registry.ctx().find<UIContext>();
    const std::uint32_t keys = readInputKeys(registry);

    // Hardware buttons (exact SignContractScreen::update() behavior + SFX)
    if ((keys & kKeyA) != 0)
    {
        playWidgetSfx(widget.touchSfxId);
        if (widget.confirmAction())
        {
            return;
        }
    }
    if ((keys & kKeyB) != 0)
    {
        playWidgetSfx(widget.touchSfxId);
        widget.backSpaceAction();
    }
    if ((keys & kKeyL) != 0)
    {
        playWidgetSfx(widget.touchSfxId);
        widget.moveCursorLeft();
    }
    if ((keys & kKeyR) != 0)
    {
        playWidgetSfx(widget.touchSfxId);
        widget.moveCursorRight();
    }

#ifdef __NDS__
    // Touch keyboard input (exact SignContractScreen::onTouch() behavior)
    if ((keys & kKeyTouch) != 0)
    {
        static OnScreenKeyboard keyboard;
        touchPosition touch{};
        touchRead(&touch);
        const unsigned char input = static_cast<unsigned char>(keyboard.evaluateInput(&touch));
        bool confirmed = false;

        switch (input)
        {
        case static_cast<unsigned char>(KEYCODES::CAPSLOCK):
            widget.toggleCapsLock();
            break;
        case static_cast<unsigned char>(KEYCODES::SHIFT):
            widget.toggleShift();
            break;
        case static_cast<unsigned char>(KEYCODES::BACKSPACE):
            widget.backSpaceAction();
            break;
        case static_cast<unsigned char>(KEYCODES::LEFT):
            widget.moveCursorLeft();
            break;
        case static_cast<unsigned char>(KEYCODES::RIGHT):
            widget.moveCursorRight();
            break;
        case static_cast<unsigned char>(KEYCODES::CONFIRM):
            confirmed = widget.confirmAction();
            break;
        case 0:
            break;
        default:
            if (widget.index < 20)
            {
                widget.writeCharacter(static_cast<char>(input));
            }
            break;
        }

        if (confirmed)
        {
            return;
        }
        playWidgetSfx(widget.touchSfxId);
    }

    // Sync linked background image between base (0) and shift (1)
    if (widget.bgDirty && ctx && ctx->activeDrawingTree && !widget.bgWidgetId.empty())
    {
        const std::string bgIdStr(widget.bgWidgetId.data(), widget.bgWidgetId.size());
        if (UIWidget* bgW = ctx->activeDrawingTree->findById(bgIdStr))
        {
            if (auto* img = etl::get_if<UIImage>(&bgW->data()))
            {
                const int targetVariant = (widget.isShift || widget.isCapsLock) ? 1 : 0;
                if (img->activeVariant != targetVariant || !img->loaded)
                {
                    img->activeVariant = targetVariant;
                    img->loaded = false;
                }
            }
        }
        widget.bgDirty = false;
    }

    if (!ctx || !ctx->textSub)
    {
        return;
    }
    TextComponent* text = ctx->textSub;
    const int lineSpacing = text->getLineSpacing();
    const int fontSize = text->getFontSize();

    // Status prompt at (10, 5)
    if (widget.statusDirty)
    {
        text->clearArea(10, 5, 246, fontSize + lineSpacing);
        text->drawText(widget.isLastName ? "Enter your last name" : "Enter your first name", 10, 5, TextColor::White);
        widget.statusDirty = false;
    }

    // Render 10+10 bold character grid at (65 + 13*i, 31/48 - lineSpacing)
    if (widget.dirty)
    {
        text->clearArea(65, 31 - lineSpacing, 132, 34 + lineSpacing);
        for (int i = 0; i < 10; ++i)
        {
            if (widget.lastName[i] == '\0' || widget.lastName[i] == ' ')
            {
                continue;
            }
            if (Glyph* g = text->getGlyph(widget.lastName[i], true))
            {
                text->drawGlyph(*g, 65 + (13 * i), 31 - lineSpacing, widget.textColor, true);
            }
        }
        for (int i = 0; i < 10; ++i)
        {
            if (widget.firstName[i] == '\0' || widget.firstName[i] == ' ')
            {
                continue;
            }
            if (Glyph* g = text->getGlyph(widget.firstName[i], true))
            {
                text->drawGlyph(*g, 65 + (13 * i), 48 - lineSpacing, widget.textColor, true);
            }
        }
        widget.dirty = false;
    }

    // Blinking 9px RichBlue underline cursor every 60 frames (frame % 60 == 30) or immediate redraw
    const bool blinkToggle = ((ctx->frameCount % 60u) == 30u);
    if (blinkToggle || widget.cursorDirty)
    {
        const bool showCursor = widget.cursorDirty ? true : !widget.cursorRendered;
        widget.cursorDirty = false;

        // Clear both cursor rows first
        text->clearArea(65, 42, 126, 1);
        text->clearArea(65, 59, 126, 1);
        if (widget.index < 20)
        {
            text->clearArea(197, 48 - lineSpacing, 30, 10);
        }

        if (showCursor)
        {
            if (widget.index >= 20)
            {
                text->drawText("End", 197, 48 - lineSpacing, TextColor::White);
            }
            else if (ctx->textSubVideoBuffer != nullptr)
            {
                const int cy = widget.isLastName ? 42 : 59;
                const int cx = 65 + (13 * (widget.isLastName ? widget.index : widget.index - 10));
                for (int i = 0; i < 9; ++i)
                {
                    drawPixel8bpp(ctx->textSubVideoBuffer, cx + i, cy, widget.cursorColor);
                }
            }
        }
        widget.cursorRendered = showCursor;
    }
#else
    (void)ctx;
    widget.dirty = false;
    widget.statusDirty = false;
    widget.bgDirty = false;
    widget.cursorDirty = false;
#endif
}
