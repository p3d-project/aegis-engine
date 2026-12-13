/**
 * @file    Widgets.cpp
 * @brief   Hardware-backed NDS 2D BG/OAM/text widget rendering + host test support
 * @author  Taha Rashid (TheBossT910 / thebosst)
 * @author  Gregory Munro (ggmini)
 **/

#include "UI.hpp"
#include "components/TextLayer.hpp"
#include "core/Keyboard.hpp"
#include "hal/Display2D.hpp"
#include "hal/Input.hpp"
#include "hal/Thread.hpp"
#include "resources/GraphicLoader.hpp"
#include "systems/AudioSystem.hpp"
#include "systems/TextSystem.hpp"
#include "types/TextTypes.hpp"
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

    return 0;
}

constexpr std::uint32_t kKeyA = aegis::hal::keyBit(aegis::hal::Key::A);
constexpr std::uint32_t kKeyB = aegis::hal::keyBit(aegis::hal::Key::B);
constexpr std::uint32_t kKeyUp = aegis::hal::keyBit(aegis::hal::Key::UP);
constexpr std::uint32_t kKeyDown = aegis::hal::keyBit(aegis::hal::Key::DOWN);
constexpr std::uint32_t kKeyL = aegis::hal::keyBit(aegis::hal::Key::L);
constexpr std::uint32_t kKeyR = aegis::hal::keyBit(aegis::hal::Key::R);
constexpr std::uint32_t kKeyTouch = aegis::hal::keyBit(aegis::hal::Key::TOUCH);

aegis::components::TextLayer* resolveTextLayer(UIContext& ctx, bool subScreen, int fontRole, bool useAltFont = false)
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
void appendBoldPrefix(std::string& out)
{
    out.push_back(static_cast<char>(kTextInstructionMarker));
    out.push_back(static_cast<char>(TextOpcode::STYLE_CHANGE));
    out.push_back(static_cast<char>(TextStyleFlag::BOLD));
}

void clearSpriteGroupHardware(aegis::hal::Screen screenTarget, UISpriteGroup& widget, bool clearPalette = true)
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
    if (clearPalette && widget.subScreen && widget.paletteSlot >= 0 && widget.paletteSlot < 16)
    {
        aegis::hal::clearSpritePaletteSlot(aegis::hal::Screen::SUB, static_cast<uint8_t>(widget.paletteSlot));
    }
    widget.activeCount = 0;
}

constexpr std::size_t kMaxCachedGroupSprites = 32u;

struct CachedSpriteGroupAsset
{
    etl::string<128> path;
    aegis::resources::GraphicLoader::RawGraphicBuffers buffers;
};

struct SpriteGroupPreloadJob
{
    etl::vector<etl::string<128>, kMaxCachedGroupSprites> paths;
    aegis::resources::GraphicLoader::RawGraphicBuffers results[kMaxCachedGroupSprites] = {};
};

etl::vector<CachedSpriteGroupAsset, kMaxCachedGroupSprites> gSpriteGroupCache;
std::unique_ptr<SpriteGroupPreloadJob> gSpriteGroupPreloadJob;
aegis::hal::TaskHandle gSpriteGroupPreloadTask = 0;

const CachedSpriteGroupAsset* findCachedGroupSprite(etl::string_view path)
{
    for (const auto& entry : gSpriteGroupCache)
    {
        if (etl::string_view(entry.path.data(), entry.path.size()) == path)
        {
            return &entry;
        }
    }
    return nullptr;
}

void storeCachedGroupSprite(const etl::string<128>& path, aegis::resources::GraphicLoader::RawGraphicBuffers&& buffers)
{
    if (buffers.tiles.get() == nullptr)
    {
        return;
    }
    if (findCachedGroupSprite(etl::string_view(path.data(), path.size())) != nullptr)
    {
        return;
    }
    if (gSpriteGroupCache.full())
    {
        aegis::hal::waitForDma();
        gSpriteGroupCache.erase(gSpriteGroupCache.begin());
    }
    gSpriteGroupCache.emplace_back(CachedSpriteGroupAsset{path, std::move(buffers)});
}

void clearSpriteGroupCache()
{
    finishUISpriteGroupPreload();
    aegis::hal::waitForDma();
    gSpriteGroupCache.clear();
}

void clearListAlertScreen(UIContext* ctx, const UIList& widget)
{
    if (ctx)
    {
        if (aegis::components::TextLayer* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain)
        {
            aegis::text::clearScreen(*alertTc);
        }
    }
}

void drawListAlert(UIContext* ctx, const UIList& widget)
{
    if (ctx)
    {
        if (aegis::components::TextLayer* alertTc = widget.subScreen ? ctx->textSub : ctx->textMain)
        {
            aegis::text::clearScreen(*alertTc);
            aegis::text::drawText(*alertTc,
                                  std::string(widget.alertText.data(), widget.alertText.size()),
                                  widget.alertX,
                                  widget.alertY,
                                  static_cast<TextColor>(widget.alertColor));
        }
    }
}

void dismissListAlert(UIContext* ctx, UIList& widget)
{
    widget.alertFrames = 0;
    widget.alertText = etl::string_view();
    widget.alertPrinted = false;
    widget.dirty = true;
    clearListAlertScreen(ctx, widget);
    if (widget.onAlertDismissed.is_valid())
    {
        widget.onAlertDismissed();
    }
}

void moveListSelection(UIList& widget, UIContext* ctx, int delta, int count)
{
    playWidgetSfx(widget.moveSfxId);
    widget.selectedIndex = (widget.selectedIndex + delta + count) % count;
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
        aegis::text::drawText(
            *ctx->textSub, std::string(widget.label.data(), widget.label.size()), x_, y_, TextColor::WHITE);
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
        aegis::components::TextLayer* tc = resolveTextLayer(*ctx, widget.subScreen, widget.fontRole);
        if (tc)
        {
            if (widget.clearW > 0 && widget.clearH > 0)
            {
                aegis::text::clearArea(*tc, widget.clearX, widget.clearY, widget.clearW, widget.clearH);
            }
            if (!widget.text.empty())
            {
                std::string str;
                if (widget.bold)
                {
                    appendBoldPrefix(str);
                }
                str.append(widget.text.data(), widget.text.size());
                aegis::text::drawText(*tc, str, x_, y_, static_cast<TextColor>(widget.color));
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
            widget.asset = ctx->graphics->loadGraphic(std::string(widget.assetPath.data(), widget.assetPath.size()),
                                                      aegis::resources::GraphicLoadFlags::TILES_AND_PALETTE);
        }
        if (!widget.altPalettePath.empty() && widget.altPalAsset.id <= -1)
        {
            widget.altPalAsset =
                ctx->graphics->loadGraphic(std::string(widget.altPalettePath.data(), widget.altPalettePath.size()),
                                           aegis::resources::GraphicLoadFlags::TILES_AND_PALETTE);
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
        clearSpriteGroupHardware(screenTarget, widget, true);
        clearSpriteGroupCache();
        widget.clearRequested = false;
        return;
    }

    if (widget.dirty && ctx->graphics)
    {
        // If an asynchronous dialogue/group preload is already running (e.g., started during slide-in),
        // finish and commit it while keeping audio pumping before checking for any remaining cache misses.
        if (gSpriteGroupPreloadTask != 0 || gSpriteGroupPreloadJob != nullptr)
        {
            while (!isUISpriteGroupPreloadDone())
            {
                audioSystem(registry);
                aegis::hal::yieldThread();
            }
            finishUISpriteGroupPreload();
        }

        // 1. Stream any uncached sprite pieces from SD/NitroFS into main RAM on a background cothread
        //    while keeping the current bust intact (zero flash) and pumping audio (zero audio stutter).
        struct SpriteLoadJob
        {
            etl::vector<etl::string<128>, maxUISpriteGroupItems> paths;
            aegis::resources::GraphicLoader::RawGraphicBuffers results[maxUISpriteGroupItems] = {};
        };

        auto job = std::make_unique<SpriteLoadJob>();
        for (std::size_t i = 0; i < widget.items.size() && i < static_cast<std::size_t>(widget.maxSprites); ++i)
        {
            const auto& item = widget.items[i];
            if (item.assetPath.empty())
            {
                continue;
            }
            const etl::string_view pathView(item.assetPath.data(), item.assetPath.size());
            if (findCachedGroupSprite(pathView) != nullptr)
            {
                continue;
            }
            bool alreadyQueued = false;
            for (const auto& queued : job->paths)
            {
                if (etl::string_view(queued.data(), queued.size()) == pathView)
                {
                    alreadyQueued = true;
                    break;
                }
            }
            if (!alreadyQueued && !job->paths.full())
            {
                etl::string<128> p;
                p.assign(pathView.data(), std::min(pathView.size(), p.max_size()));
                job->paths.push_back(p);
            }
        }

        if (!job->paths.empty())
        {
            auto worker = [](void* arg) -> int
            {
                auto* j = static_cast<SpriteLoadJob*>(arg);
                for (std::size_t i = 0; i < j->paths.size(); ++i)
                {
                    j->results[i] = aegis::resources::GraphicLoader::loadGraphicBuffers(
                        std::string(j->paths[i].data(), j->paths[i].size()),
                        aegis::resources::GraphicLoadFlags::TILES_AND_PALETTE);
                    aegis::hal::yieldThread();
                }
                return 0;
            };

            const aegis::hal::TaskHandle task = aegis::hal::spawnTask(worker, job.get(), 8192);
            if (task != 0)
            {
                while (!aegis::hal::isTaskDone(task))
                {
                    audioSystem(registry);
                    aegis::hal::yieldThread();
                }
                aegis::hal::joinTask(task);
            }
            else
            {
                worker(job.get());
            }

            // Store loaded sprites in the bounded RAM cache for instant repeat character switches.
            for (std::size_t i = 0; i < job->paths.size(); ++i)
            {
                storeCachedGroupSprite(job->paths[i], std::move(job->results[i]));
            }
        }

        // 2. Atomic hardware swap on the main thread (all data is already in main RAM — no SD I/O here).
        //    Skip zeroing the palette slot since the new bust palette overwrites it immediately (zero black flash).
        clearSpriteGroupHardware(screenTarget, widget, widget.items.empty());

        int placed = 0;
        bool paletteCopied = false;
        for (std::size_t i = 0; i < widget.items.size() && placed < widget.maxSprites; ++i)
        {
            const auto& item = widget.items[i];
            if (item.assetPath.empty())
            {
                continue;
            }
            const CachedSpriteGroupAsset* cached =
                findCachedGroupSprite(etl::string_view(item.assetPath.data(), item.assetPath.size()));
            if (!cached || cached->buffers.tiles.get() == nullptr)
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
            aegis::hal::uploadSpriteTiles(gfx, cached->buffers.tiles.get(), cached->buffers.tiles.length());
            if (!paletteCopied && cached->buffers.pal.get() != nullptr)
            {
                aegis::hal::uploadSpritePalette(screenTarget,
                                                cached->buffers.pal.get(),
                                                cached->buffers.pal.length(),
                                                static_cast<uint8_t>(widget.paletteSlot),
                                                depth == aegis::hal::SpriteColorDepth::COLOR_256);
                paletteCopied = true;
            }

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
    aegis::components::TextLayer* tc = resolveTextLayer(*ctx, widget.subScreen, widget.fontRole, widget.useAltFont);
    if (!tc)
    {
        widget.dirty = false;
        return;
    }

    if (widget.clearBeforeDraw && widget.width > 0 && widget.height > 0)
    {
        aegis::text::clearArea(*tc, x_, y_, widget.width, widget.height);
    }

    std::string str;
    if (widget.bold)
    {
        appendBoldPrefix(str);
    }
    str.append(widget.text.data(), widget.text.size());

    if (widget.typewriter)
    {
        const int maxX = (widget.width > 0) ? (x_ + widget.width) : 256;
        const int maxY = (widget.height > 0) ? (y_ + widget.height) : 0;
        aegis::text::appearText(*tc, str, x_, y_, static_cast<TextColor>(widget.color), maxX, maxY, widget.hyphenate);
    }
    else
    {
        aegis::text::drawText(*tc, str, x_, y_, static_cast<TextColor>(widget.color));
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

    // 1. Active alert handling (blocks menu input until expired or A/B skipped)
    if (widget.alertFrames > 0)
    {
        if (!widget.alertPrinted)
        {
            drawListAlert(ctx, widget);
            widget.alertPrinted = true;
        }
        else if ((keys & (kKeyA | kKeyB)) != 0)
        {
            playWidgetSfx((keys & kKeyA) ? widget.selectSfxId : widget.cancelSfxId);
            dismissListAlert(ctx, widget);
            return;
        }

        if (widget.alertFrames > 0)
        {
            --widget.alertFrames;
            if (widget.alertFrames == 0)
            {
                dismissListAlert(ctx, widget);
            }
        }
        return;
    }

    // 2. Selection X-slide animation tracking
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
            moveListSelection(widget, ctx, 1, count);
        }
        else if ((keys & kKeyUp) != 0)
        {
            moveListSelection(widget, ctx, -1, count);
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

    // If onSelect triggered an alert, draw it immediately on this frame
    if (widget.alertFrames > 0 && !widget.alertPrinted)
    {
        drawListAlert(ctx, widget);
        widget.alertPrinted = true;
        return;
    }

    // 4. Blinking header
    if (ctx && widget.blinkHeader && !widget.headerText.empty())
    {
        aegis::components::TextLayer* hdrTc = widget.subScreen ? ctx->textSub : ctx->textMain;
        if (hdrTc)
        {
            const int hdrH = hdrTc->fontSize + hdrTc->lineSpacing;
            const uint32_t period =
                widget.headerBlinkFrames > 0 ? static_cast<uint32_t>(widget.headerBlinkFrames) : 60u;
            const uint32_t halfPeriod = period / 2u;
            if (widget.dirty)
            {
                aegis::text::clearArea(*hdrTc, widget.headerX, widget.headerY, widget.clearWidth, hdrH);
            }
            if ((ctx->frameCount % period) < halfPeriod)
            {
                aegis::text::drawText(*hdrTc,
                                      std::string(widget.headerText.data(), widget.headerText.size()),
                                      widget.headerX,
                                      widget.headerY,
                                      static_cast<TextColor>(widget.headerColor));
            }
            else
            {
                aegis::text::clearArea(*hdrTc, widget.headerX, widget.headerY, widget.clearWidth, hdrH);
            }
        }
    }

    // 5. Render visible option rows
    if (widget.dirty && ctx)
    {
        aegis::components::TextLayer* tc = resolveTextLayer(*ctx, widget.subScreen, widget.fontRole);
        if (tc)
        {
            if (widget.clearBeforeDraw)
            {
                const int clearH = widget.visibleCount * widget.lineSpacing + tc->lineSpacing;
                const int clearX = widget.slideAnim ? 0 : x_;
                aegis::text::clearArea(*tc, clearX, y_, widget.clearWidth, clearH);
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
                aegis::text::drawText(*tc,
                                      line,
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

    // Hardware button actions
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

    // Touch keyboard input
    if ((keys & kKeyTouch) != 0)
    {
        const aegis::hal::TouchPoint touch = aegis::hal::readTouch();
        const unsigned char input = static_cast<unsigned char>(widget.keyboard.evaluateInput(&touch));
        bool confirmed = false;

        switch (input)
        {
        case static_cast<unsigned char>(KeyboardAction::CAPS_LOCK):
            widget.toggleCapsLock();
            break;
        case static_cast<unsigned char>(KeyboardAction::SHIFT):
            widget.toggleShift();
            break;
        case static_cast<unsigned char>(KeyboardAction::BACKSPACE):
            widget.backSpaceAction();
            break;
        case static_cast<unsigned char>(KeyboardAction::LEFT):
            widget.moveCursorLeft();
            break;
        case static_cast<unsigned char>(KeyboardAction::RIGHT):
            widget.moveCursorRight();
            break;
        case static_cast<unsigned char>(KeyboardAction::CONFIRM):
            confirmed = widget.confirmAction();
            break;
        case static_cast<unsigned char>(KeyboardAction::NONE):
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
    aegis::components::TextLayer* text = ctx->textSub;
    const int lineSpacing = text->lineSpacing;
    const int fontSize = text->fontSize;

    // Data-driven status prompt
    if (widget.statusDirty)
    {
        aegis::text::clearArea(*text, widget.promptX, widget.promptY, widget.promptClearW, fontSize + lineSpacing);
        const auto& prompt = widget.isLastName ? widget.promptLine1 : widget.promptLine2;
        if (!prompt.empty())
        {
            aegis::text::drawText(*text,
                                  std::string(prompt.data(), prompt.size()),
                                  widget.promptX,
                                  widget.promptY,
                                  static_cast<TextColor>(widget.promptColor));
        }
        widget.statusDirty = false;
    }

    // Render 10+10 character grid
    if (widget.dirty)
    {
        aegis::text::clearArea(
            *text, widget.gridX, widget.gridRow1Y - lineSpacing, widget.gridClearW, widget.gridClearH + lineSpacing);
        for (int i = 0; i < 10; ++i)
        {
            if (widget.lastName[i] == '\0' || widget.lastName[i] == ' ')
            {
                continue;
            }
            if (const Glyph* g = aegis::text::getGlyph(*text, widget.lastName[i], widget.boldChars))
            {
                aegis::text::drawGlyph(*text,
                                       *g,
                                       widget.gridX + (widget.gridCharStepX * i),
                                       widget.gridRow1Y - lineSpacing,
                                       widget.textColor,
                                       widget.boldChars);
            }
        }
        for (int i = 0; i < 10; ++i)
        {
            if (widget.firstName[i] == '\0' || widget.firstName[i] == ' ')
            {
                continue;
            }
            if (const Glyph* g = aegis::text::getGlyph(*text, widget.firstName[i], widget.boldChars))
            {
                aegis::text::drawGlyph(*text,
                                       *g,
                                       widget.gridX + (widget.gridCharStepX * i),
                                       widget.gridRow2Y - lineSpacing,
                                       widget.textColor,
                                       widget.boldChars);
            }
        }
        widget.dirty = false;
    }

    // Blinking underline cursor or immediate redraw
    const uint32_t blinkPeriod = widget.blinkPeriodFrames > 0 ? static_cast<uint32_t>(widget.blinkPeriodFrames) : 60u;
    const bool blinkToggle = ((ctx->frameCount % blinkPeriod) == (blinkPeriod / 2u));
    if (blinkToggle || widget.cursorDirty)
    {
        const bool showCursor = widget.cursorDirty ? true : !widget.cursorRendered;
        widget.cursorDirty = false;

        // Clear both cursor rows first
        aegis::text::clearArea(*text, widget.gridX, widget.cursorRow1Y, widget.cursorClearW, 1);
        aegis::text::clearArea(*text, widget.gridX, widget.cursorRow2Y, widget.cursorClearW, 1);
        if (widget.index < 20)
        {
            aegis::text::clearArea(
                *text, widget.confirmX, widget.confirmY - lineSpacing, widget.confirmClearW, widget.confirmClearH);
        }

        if (showCursor)
        {
            if (widget.index >= 20)
            {
                if (!widget.confirmLabel.empty())
                {
                    aegis::text::drawText(*text,
                                          std::string(widget.confirmLabel.data(), widget.confirmLabel.size()),
                                          widget.confirmX,
                                          widget.confirmY - lineSpacing,
                                          static_cast<TextColor>(widget.promptColor));
                }
            }
            else if (ctx->textSubVideoBuffer != nullptr)
            {
                const int cy = widget.isLastName ? widget.cursorRow1Y : widget.cursorRow2Y;
                const int cx =
                    widget.gridX + (widget.gridCharStepX * (widget.isLastName ? widget.index : widget.index - 10));
                for (int i = 0; i < widget.cursorWidth; ++i)
                {
                    drawPixel8bpp(ctx->textSubVideoBuffer, cx + i, cy, widget.cursorColor);
                }
            }
        }
        widget.cursorRendered = showCursor;
    }
}

void preloadUISpriteGroupAssets(etl::span<const etl::string_view> paths)
{
    finishUISpriteGroupPreload();
    if (paths.empty())
    {
        return;
    }

    auto job = std::make_unique<SpriteGroupPreloadJob>();
    for (const etl::string_view pathView : paths)
    {
        if (pathView.empty() || findCachedGroupSprite(pathView) != nullptr)
        {
            continue;
        }
        bool alreadyQueued = false;
        for (const auto& queued : job->paths)
        {
            if (etl::string_view(queued.data(), queued.size()) == pathView)
            {
                alreadyQueued = true;
                break;
            }
        }
        if (!alreadyQueued && !job->paths.full())
        {
            etl::string<128> p;
            p.assign(pathView.data(), std::min(pathView.size(), p.max_size()));
            job->paths.push_back(p);
        }
    }

    if (job->paths.empty())
    {
        return;
    }

    auto worker = [](void* arg) -> int
    {
        auto* j = static_cast<SpriteGroupPreloadJob*>(arg);
        for (std::size_t i = 0; i < j->paths.size(); ++i)
        {
            j->results[i] = aegis::resources::GraphicLoader::loadGraphicBuffers(
                std::string(j->paths[i].data(), j->paths[i].size()),
                aegis::resources::GraphicLoadFlags::TILES_AND_PALETTE);
            aegis::hal::yieldThread();
        }
        return 0;
    };

    gSpriteGroupPreloadJob = std::move(job);
    gSpriteGroupPreloadTask = aegis::hal::spawnTask(worker, gSpriteGroupPreloadJob.get(), 8192);
    if (gSpriteGroupPreloadTask == 0)
    {
        worker(gSpriteGroupPreloadJob.get());
        finishUISpriteGroupPreload();
    }
}

bool isUISpriteGroupPreloadDone()
{
    return gSpriteGroupPreloadTask == 0 || aegis::hal::isTaskDone(gSpriteGroupPreloadTask);
}

void finishUISpriteGroupPreload()
{
    if (gSpriteGroupPreloadTask != 0)
    {
        aegis::hal::joinTask(gSpriteGroupPreloadTask);
        gSpriteGroupPreloadTask = 0;
    }
    if (gSpriteGroupPreloadJob != nullptr)
    {
        for (std::size_t i = 0; i < gSpriteGroupPreloadJob->paths.size(); ++i)
        {
            storeCachedGroupSprite(gSpriteGroupPreloadJob->paths[i], std::move(gSpriteGroupPreloadJob->results[i]));
        }
        gSpriteGroupPreloadJob.reset();
    }
}
