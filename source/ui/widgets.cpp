/**
 * @file    widgets.cpp
 * @brief   Hardware-backed NDS 2D BG/OAM/TextComponent widget rendering + host test support
 * @author  Taha Rashid (TheBossT910 / thebosst)
 **/

#include "components_generated.h"
#include "types/uiTypes.hpp"
#include "ui.hpp"
#include "uiDetail.hpp"
#include <cstdio>
#include <string>

#ifdef __NDS__
#include "components/GraphicsComponent.hpp"
#include "components/TextComponent.hpp"
#include "core/keyboard.hpp"
#include "utils/RenderUtils.hpp"
#include "utils/TextUtils.hpp"
#include <nds.h>
#endif

namespace
{
std::uint32_t readInputKeys(entt::registry& registry)
{
    if (auto* ctx = registry.ctx().find<UIContext>(); ctx && ctx->keysDown != 0)
    {
        return ctx->keysDown;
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
    return keys;
}

#ifdef __NDS__
constexpr std::uint32_t kKeyA = KEY_A;
constexpr std::uint32_t kKeyB = KEY_B;
constexpr std::uint32_t kKeyUp = KEY_UP;
constexpr std::uint32_t kKeyDown = KEY_DOWN;
#else
constexpr std::uint32_t kKeyA = (1u << 0);
constexpr std::uint32_t kKeyB = (1u << 1);
constexpr std::uint32_t kKeyUp = (1u << 6);
constexpr std::uint32_t kKeyDown = (1u << 7);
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
        TextComponent* tc = widget.subScreen ? ctx->textSub : ctx->textMain;
        if (tc)
        {
            tc->drawText(
                std::string(widget.text.data(), widget.text.size()), x_, y_, static_cast<TextColor>(widget.color));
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
    if (widget.loaded || widget.assetPath.empty())
    {
        return;
    }
    auto* ctx = registry.ctx().find<UIContext>();
    if (!ctx || !ctx->graphics)
    {
        return;
    }

    const int bgId = (widget.bgLayer >= 0) ? widget.bgLayer : (widget.subScreen ? ctx->bgSub[0] : ctx->bgMain[0]);
    if (bgId < 0)
    {
        return;
    }

    GraphicAsset asset = ctx->graphics->loadGraphic(std::string(widget.assetPath.data(), widget.assetPath.size()));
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
            // Preserve the default text palette (slots 235..255) so sub/main text stays visible
            aegis::text::loadDefaultPalette();
        }
        aegis::render::showBg(bgId);
        ctx->graphics->unloadGraphic(asset);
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
    if (!oam || widget.oamIndex < 0)
    {
        return;
    }
    oamSetXY(oam, widget.oamIndex, x_, y_);
    oamSetHidden(oam, widget.oamIndex, !visible_);
#else
    (void)registry;
    (void)widget;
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
    TextComponent* tc =
        widget.subScreen ? (widget.useAltFont && ctx->textSubAlt ? ctx->textSubAlt : ctx->textSub) : ctx->textMain;
    if (!tc)
    {
        return;
    }

    if (widget.clearBeforeDraw && widget.width > 0 && widget.height > 0)
    {
        tc->clearArea(x_, y_, widget.width, widget.height);
    }

    const std::string str(widget.text.data(), widget.text.size());
    if (widget.typewriter)
    {
        tc->appearText(str, x_, y_, static_cast<TextColor>(widget.color));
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

    const std::uint32_t keys = readInputKeys(registry);
    const int count = static_cast<int>(widget.items.size());

    if (count > 0)
    {
        if ((keys & kKeyDown) != 0)
        {
            widget.selectedIndex = (widget.selectedIndex + 1) % count;
            if (widget.selectedIndex < widget.scrollOffset)
            {
                widget.scrollOffset = widget.selectedIndex;
            }
            else if (widget.selectedIndex >= widget.scrollOffset + widget.visibleCount)
            {
                widget.scrollOffset = widget.selectedIndex - widget.visibleCount + 1;
            }
            widget.dirty = true;
            if (widget.onMove.is_valid())
            {
                widget.onMove(widget.selectedIndex);
            }
        }
        else if ((keys & kKeyUp) != 0)
        {
            widget.selectedIndex = (widget.selectedIndex - 1 + count) % count;
            if (widget.selectedIndex < widget.scrollOffset)
            {
                widget.scrollOffset = widget.selectedIndex;
            }
            else if (widget.selectedIndex >= widget.scrollOffset + widget.visibleCount)
            {
                widget.scrollOffset = widget.selectedIndex - widget.visibleCount + 1;
            }
            widget.dirty = true;
            if (widget.onMove.is_valid())
            {
                widget.onMove(widget.selectedIndex);
            }
        }
        else if ((keys & kKeyA) != 0 && widget.onSelect.is_valid())
        {
            widget.onSelect(widget.selectedIndex);
        }
    }

    if ((keys & kKeyB) != 0 && widget.onCancel.is_valid())
    {
        widget.onCancel();
    }

    if (widget.alertFrames > 0)
    {
        --widget.alertFrames;
        if (widget.alertFrames == 0)
        {
            widget.alertText = etl::string_view();
            widget.dirty = true;
        }
    }

#ifdef __NDS__
    if (widget.dirty)
    {
        if (auto* ctx = registry.ctx().find<UIContext>())
        {
            TextComponent* tc = widget.subScreen ? ctx->textSub : ctx->textMain;
            if (tc)
            {
                const int clearH = widget.visibleCount * widget.lineSpacing + 16;
                tc->clearArea(x_, y_, 220, clearH);

                if (widget.alertFrames > 0 && !widget.alertText.empty())
                {
                    tc->drawText(std::string(widget.alertText.data(), widget.alertText.size()),
                                 x_,
                                 y_,
                                 static_cast<TextColor>(widget.selectedColor));
                }
                else
                {
                    const int endIdx = std::min(count, widget.scrollOffset + widget.visibleCount);
                    for (int i = widget.scrollOffset; i < endIdx; ++i)
                    {
                        const int row = i - widget.scrollOffset;
                        const bool sel = (i == widget.selectedIndex);
                        std::string line = sel ? "> " : "  ";
                        line.append(widget.items[i].data(), widget.items[i].size());
                        tc->drawText(line,
                                     x_,
                                     y_ + row * widget.lineSpacing,
                                     static_cast<TextColor>(sel ? widget.selectedColor : widget.color));
                    }
                }
                widget.dirty = false;
            }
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
    (void)registry;
    if (!widget.onTouch.is_valid())
    {
        return;
    }

#ifdef __NDS__
    if ((keysDown() & KEY_TOUCH) != 0)
    {
        touchPosition touch{};
        touchRead(&touch);
        if (touch.px >= x_ && touch.px < x_ + widget.width && touch.py >= y_ && touch.py < y_ + widget.height)
        {
            widget.onTouch(touch.px, touch.py);
        }
    }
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
    if ((keys & KEY_TOUCH) != 0)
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
