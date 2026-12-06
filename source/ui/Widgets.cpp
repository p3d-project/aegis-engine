/**
 * @file    Widgets.cpp
 * @brief   Hardware-backed NDS 2D BG/OAM/TextComponent widget rendering + host test support
 * @author  Taha Rashid (TheBossT910 / thebosst)
 **/

#include "UI.hpp"
#include "components/GraphicsComponent.hpp"
#include "components/TextComponent.hpp"
#include "components_generated.h"
#include "core/Keyboard.hpp"
#include "hal/Display2D.hpp"
#include "hal/Input.hpp"
#include "systems/AudioSystem.hpp"
#include "types/UITypes.hpp"
#include "utils/RenderUtils.hpp"
#include "utils/TextUtils.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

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

constexpr std::uint32_t kKeyA = aegis::hal::keyBit(aegis::hal::Key::A);
constexpr std::uint32_t kKeyB = aegis::hal::keyBit(aegis::hal::Key::B);
constexpr std::uint32_t kKeyUp = aegis::hal::keyBit(aegis::hal::Key::UP);
constexpr std::uint32_t kKeyDown = aegis::hal::keyBit(aegis::hal::Key::DOWN);
constexpr std::uint32_t kKeyL = aegis::hal::keyBit(aegis::hal::Key::L);
constexpr std::uint32_t kKeyR = aegis::hal::keyBit(aegis::hal::Key::R);
constexpr std::uint32_t kKeyTouch = aegis::hal::keyBit(aegis::hal::Key::TOUCH);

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

aegis::hal::SpriteColorDepth resolveColorDepth(int colorFormat)
{
    return (colorFormat == 256) ? aegis::hal::SpriteColorDepth::COLOR_256 : aegis::hal::SpriteColorDepth::COLOR_16;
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
    const uint16_t currentWord = videoBuffer[wordIndex];
    if ((x & 1) == 0)
    {
        videoBuffer[wordIndex] = static_cast<uint16_t>((currentWord & 0xFF00) | (paletteValue & 0xFF));
    }
    else
    {
        videoBuffer[wordIndex] = static_cast<uint16_t>((currentWord & 0x00FF) | ((paletteValue & 0xFF) << 8));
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
    const std::uint32_t keys = readInputKeys(registry);
    if (auto* ctx = registry.ctx().find<UIContext>(); ctx && ctx->textSub && !widget.label.empty())
    {
        ctx->textSub->drawText(std::string(widget.label.data(), widget.label.size()), x_, y_, TextColor::WHITE);
    }
    if ((keys & kKeyA) != 0 && widget.onClick.is_valid())
    {
        widget.onClick();
    }
}

void UIWidget::onDraw(entt::registry& registry, UILabel& widget)
{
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
        else
        {
            widget.dirty = false;
        }
    }
    else
    {
        widget.dirty = false;
    }
}

void UIWidget::onDraw(entt::registry& registry, UIPanel& widget)
{
    (void)registry;
    (void)widget;
}

void UIWidget::onDraw(entt::registry& registry, UIImage& widget)
{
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

    const aegis::hal::Screen screenTarget = widget.subScreen ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN;
    GraphicAsset asset = ctx->graphics->loadGraphic(std::string(chosenPath.data(), chosenPath.size()));
    if (asset.tiles != nullptr)
    {
        aegis::hal::uploadBgTiles(bgId, asset.tiles, asset.tilesLen);
        if (asset.map != nullptr && asset.mapLen > 0)
        {
            aegis::hal::clearBgMap(bgId, 2048);
            aegis::hal::uploadBgMap(bgId, asset.map, asset.mapLen);
        }
        if (asset.pal != nullptr && asset.palLen > 0)
        {
            aegis::hal::uploadBgPalette(screenTarget, asset.pal, asset.palLen);
            if (widget.copyToSpritePalette)
            {
                aegis::hal::uploadSpritePalette(screenTarget, asset.pal, asset.palLen, 0, true);
            }
            // Preserve the default text palette (slots 235..255) so sub/main text stays visible
            aegis::text::loadDefaultPalette();
        }
        aegis::render::showBg(bgId);
        ctx->graphics->unloadGraphic(asset);
        widget.resolvedBgId = bgId;
        widget.loaded = true;
    }
}

void UIWidget::onDraw(entt::registry& registry, UISprite& widget)
{
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return;
    }

    const aegis::hal::Screen screenTarget = widget.subScreen ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN;
    const aegis::hal::SpriteDims dims =
        aegis::hal::resolveSpriteDims(widget.spriteWidth, widget.spriteHeight, widget.spriteSize);
    const aegis::hal::SpriteColorDepth depth = resolveColorDepth(widget.colorFormat);

    // Lazy-load tiles/palettes & allocate OAM VRAM once per screen lifetime
    if (!widget.loaded && !widget.assetPath.empty() && ctx->graphics)
    {
        if (widget.oamIndex < 0)
        {
            widget.oamIndex = ctx->allocateOamSlots(widget.subScreen, 1);
            if (widget.oamIndex < 0)
            {
                return;
            }
        }
        if (widget.gfx == nullptr)
        {
            widget.gfx = aegis::hal::allocSpriteGfx(screenTarget, dims, depth);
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
            aegis::hal::uploadSpriteTiles(widget.gfx, widget.asset.tiles, widget.asset.tilesLen);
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
            aegis::hal::uploadSpritePalette(screenTarget,
                                            palSrc.pal,
                                            palSrc.palLen,
                                            static_cast<uint8_t>(widget.paletteSlot),
                                            depth == aegis::hal::SpriteColorDepth::COLOR_256);
        }
        widget.paletteDirty = false;
    }

    aegis::hal::SpriteDrawDesc desc{};
    desc.x = static_cast<int16_t>(x_ + widget.offsetX);
    desc.y = static_cast<int16_t>(y_ + widget.offsetY);
    desc.priority = static_cast<uint8_t>(widget.priority);
    desc.paletteSlot = static_cast<uint8_t>(widget.paletteSlot);
    desc.dims = dims;
    desc.depth = depth;
    desc.gfx = widget.gfx;
    desc.affineIndex = static_cast<int8_t>(widget.affineIndex);
    desc.sizeDouble = widget.sizeDouble;
    desc.hidden = !visible_;
    desc.hflip = widget.hflip;
    desc.vflip = widget.vflip;
    desc.mosaic = widget.mosaic;
    aegis::hal::setSprite(screenTarget, widget.oamIndex, desc);
}

void UIWidget::onDraw(entt::registry& registry, UISpriteGroup& widget)
{
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        return;
    }
    const aegis::hal::Screen screenTarget = widget.subScreen ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN;

    if (widget.startOamIndex < 0)
    {
        widget.startOamIndex = ctx->allocateOamSlots(widget.subScreen, widget.maxSprites);
        if (widget.startOamIndex < 0)
        {
            return;
        }
    }

    if (widget.clearRequested)
    {
        if (widget.activeCount > 0)
        {
            aegis::hal::clearSprites(screenTarget, widget.startOamIndex, widget.activeCount);
        }
        for (int i = 0; i < widget.maxSprites && i < static_cast<int>(maxUISpriteGroupItems); ++i)
        {
            if (widget.gfxSlots[i] != nullptr)
            {
                aegis::hal::freeSpriteGfx(screenTarget, widget.gfxSlots[i]);
                widget.gfxSlots[i] = nullptr;
            }
        }
        if (widget.subScreen && widget.paletteSlot >= 0 && widget.paletteSlot < 16)
        {
            aegis::hal::clearSpritePaletteSlot(aegis::hal::Screen::SUB, static_cast<uint8_t>(widget.paletteSlot));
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
            aegis::hal::clearSprites(screenTarget, widget.startOamIndex, widget.activeCount);
        }
        for (int i = 0; i < widget.maxSprites && i < static_cast<int>(maxUISpriteGroupItems); ++i)
        {
            if (widget.gfxSlots[i] != nullptr)
            {
                aegis::hal::freeSpriteGfx(screenTarget, widget.gfxSlots[i]);
                widget.gfxSlots[i] = nullptr;
            }
        }
        if (widget.subScreen && widget.paletteSlot >= 0 && widget.paletteSlot < 16)
        {
            aegis::hal::clearSpritePaletteSlot(aegis::hal::Screen::SUB, static_cast<uint8_t>(widget.paletteSlot));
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
            const aegis::hal::SpriteDims dims = aegis::hal::resolveSpriteDims(item.width, item.height, 64);
            const aegis::hal::SpriteColorDepth depth = resolveColorDepth(item.colorFormat);
            aegis::hal::SpriteGfxHandle gfx = aegis::hal::allocSpriteGfx(screenTarget, dims, depth);
            if (!gfx)
            {
                continue;
            }
            GraphicAsset asset = ctx->graphics->loadGraphic(std::string(item.assetPath.data(), item.assetPath.size()));
            if (asset.tiles == nullptr)
            {
                ctx->graphics->unloadGraphic(asset);
                aegis::hal::freeSpriteGfx(screenTarget, gfx);
                continue;
            }
            aegis::hal::uploadSpriteTiles(gfx, asset.tiles, asset.tilesLen);
            if (!paletteCopied && asset.pal != nullptr)
            {
                aegis::hal::uploadSpritePalette(screenTarget,
                                                asset.pal,
                                                asset.palLen,
                                                static_cast<uint8_t>(widget.paletteSlot),
                                                depth == aegis::hal::SpriteColorDepth::COLOR_256);
                paletteCopied = true;
            }
            ctx->graphics->unloadGraphic(asset);

            widget.gfxSlots[placed] = gfx;
            aegis::hal::SpriteDrawDesc desc{};
            desc.x = static_cast<int16_t>(item.x + widget.offsetX);
            desc.y = static_cast<int16_t>(item.y + widget.offsetY);
            desc.priority = static_cast<uint8_t>(item.priority);
            desc.paletteSlot = static_cast<uint8_t>(widget.paletteSlot);
            desc.dims = dims;
            desc.depth = depth;
            desc.gfx = gfx;
            desc.affineIndex = -1;
            desc.hidden = !visible_;
            desc.hflip = item.hflip;
            desc.vflip = item.vflip;
            aegis::hal::setSprite(screenTarget, widget.startOamIndex + placed, desc);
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
            aegis::hal::setSpriteXY(screenTarget,
                                    widget.startOamIndex + i,
                                    static_cast<int16_t>(widget.items[i].x + widget.offsetX),
                                    static_cast<int16_t>(widget.items[i].y + widget.offsetY));
            aegis::hal::setSpriteHidden(screenTarget, widget.startOamIndex + i, !visible_);
        }
    }
}

void UIWidget::onDraw(entt::registry& registry, UITextBox& widget)
{
    if (!widget.dirty)
    {
        return;
    }
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx)
    {
        widget.dirty = false;
        return;
    }
    TextComponent* tc = resolveTextComponent(*ctx, widget.subScreen, widget.fontRole, widget.useAltFont);
    if (!tc)
    {
        widget.dirty = false;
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
            if (ctx)
            {
                TextComponent* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain;
                if (alertTc)
                {
                    alertTc->clearScreen();
                    alertTc->drawText(
                        std::string(widget.alertText.data(), widget.alertText.size()), 0, 0, TextColor::WHITE);
                }
            }
            widget.alertPrinted = true;
        }
        else if ((keys & (kKeyA | kKeyB)) != 0)
        {
            playWidgetSfx((keys & kKeyA) ? widget.selectSfxId : widget.cancelSfxId);
            widget.alertFrames = 0;
            widget.alertText = etl::string_view();
            widget.alertPrinted = false;
            widget.dirty = true;
            if (ctx)
            {
                TextComponent* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain;
                if (alertTc)
                {
                    alertTc->clearScreen();
                }
            }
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
                if (ctx)
                {
                    TextComponent* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain;
                    if (alertTc)
                    {
                        alertTc->clearScreen();
                    }
                }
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
                .ease(UIEase::OUT_BACK)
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
                    .ease(UIEase::OUT_BACK)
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
                    .ease(UIEase::OUT_BACK)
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
        if (ctx)
        {
            TextComponent* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain;
            if (alertTc)
            {
                alertTc->clearScreen();
                alertTc->drawText(
                    std::string(widget.alertText.data(), widget.alertText.size()), 0, 0, TextColor::WHITE);
            }
        }
        widget.alertPrinted = true;
        return;
    }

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
                    std::string(widget.headerText.data(), widget.headerText.size()), 0, 0, TextColor::WHITE);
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
        else
        {
            widget.dirty = false;
        }
    }
    else
    {
        widget.dirty = false;
    }
}

/**
 * @brief Intentional stub reserved for future HP/SP progress bar rendering.
 */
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

    const std::uint32_t keys = readInputKeys(registry);
    if ((keys & kKeyTouch) != 0)
    {
        const aegis::hal::TouchPoint touch = aegis::hal::readTouch();
        if (touch.px >= x_ && touch.px <= x_ + widget.width && touch.py >= y_ && touch.py <= y_ + widget.height)
        {
            playWidgetSfx(widget.touchSfxId);
            widget.onTouch(touch.px, touch.py);
        }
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

    // Touch keyboard input (exact SignContractScreen::onTouch() behavior)
    if ((keys & kKeyTouch) != 0)
    {
        const aegis::hal::TouchPoint touch = aegis::hal::readTouch();
        const unsigned char input = static_cast<unsigned char>(widget.keyboard.evaluateInput(&touch));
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
        text->drawText(widget.isLastName ? "Enter your last name" : "Enter your first name", 10, 5, TextColor::WHITE);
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
                text->drawText("End", 197, 48 - lineSpacing, TextColor::WHITE);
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
}
