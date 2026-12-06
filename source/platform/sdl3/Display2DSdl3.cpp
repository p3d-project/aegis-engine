/**
 * @file    Display2DSdl3.cpp
 * @brief   Native PC (SDL3 software NDS 2D compositor) implementation of aegis::hal::Display2D.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Display2D.hpp"
#include "platform/sdl3/Sdl3Internal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace aegis::hal
{
namespace
{
constexpr double kPi = 3.14159265358979323846;

struct BgLayerState
{
    bool active = false;
    bool visible = true;
    BgFormat format = BgFormat::TEXT_8BPP;
    uint8_t priority = 0;
    int mapWidthPx = 256;
    int mapHeightPx = 256;
    int scrollX = 0;
    int scrollY = 0;
    int centerX = 0;
    int centerY = 0;
    int16_t rotAngle = 0;
    int scaleX = 256;
    int scaleY = 256;
    bool hasAffine = false;
    bool hasExtPalette = false;
    std::vector<uint8_t> tiles;
    std::vector<uint16_t> map;
    std::vector<uint16_t> bitmap; // 256 * 256 pixels max (8bpp packed 2/word or 16bpp 1/word)
};

struct SpriteTileBuffer
{
    std::vector<uint8_t> data;
    SpriteDims dims = SpriteDims::S_32X32;
    SpriteColorDepth depth = SpriteColorDepth::COLOR_16;
};

struct SpriteSlotState
{
    bool active = false;
    bool blended = false;
    SpriteDrawDesc desc{};
};

struct AffineMatrixState
{
    int16_t angle = 0;
    int sx = 256;
    int sy = 256;
};

struct ScreenState
{
    BgLayerState bg[4]{};
    uint8_t bg0Priority3D = 0;
    std::array<uint16_t, 256> bgPalette{};
    std::array<std::array<uint16_t, 256>, 4> bgExtPalette{};
    bool bgExtPaletteEnabled = false;
    std::array<uint16_t, 256> spritePalette{};
    std::array<SpriteSlotState, 128> sprites{};
    std::array<AffineMatrixState, 32> affine{};
    uint16_t bldcnt = 0;
    uint8_t eva = 16;
    uint8_t evb = 0;
    int8_t brightness = 0;
};

ScreenState gScreens[2]{};

inline uint32_t rgb555ToRgba(uint16_t c)
{
    const uint32_t r = ((c & 0x1Fu) * 255u) / 31u;
    const uint32_t g = (((c >> 5) & 0x1Fu) * 255u) / 31u;
    const uint32_t b = (((c >> 10) & 0x1Fu) * 255u) / 31u;
    return r | (g << 8) | (b << 16) | 0xFF000000u;
}

inline uint32_t blendRgba(uint32_t dst, uint32_t src, uint8_t eva, uint8_t evb)
{
    const uint32_t sr = src & 0xFFu;
    const uint32_t sg = (src >> 8) & 0xFFu;
    const uint32_t sb = (src >> 16) & 0xFFu;
    const uint32_t dr = dst & 0xFFu;
    const uint32_t dg = (dst >> 8) & 0xFFu;
    const uint32_t db = (dst >> 16) & 0xFFu;

    const uint32_t r = std::min<uint32_t>(255u, (sr * eva + dr * evb) >> 4);
    const uint32_t g = std::min<uint32_t>(255u, (sg * eva + dg * evb) >> 4);
    const uint32_t b = std::min<uint32_t>(255u, (sb * eva + db * evb) >> 4);
    return r | (g << 8) | (b << 16) | 0xFF000000u;
}

void dimsToPixels(SpriteDims dims, int& outW, int& outH)
{
    switch (dims)
    {
    case SpriteDims::S_8X8:
        outW = 8;
        outH = 8;
        break;
    case SpriteDims::S_16X8:
        outW = 16;
        outH = 8;
        break;
    case SpriteDims::S_8X16:
        outW = 8;
        outH = 16;
        break;
    case SpriteDims::S_16X16:
        outW = 16;
        outH = 16;
        break;
    case SpriteDims::S_32X16:
        outW = 32;
        outH = 16;
        break;
    case SpriteDims::S_16X32:
        outW = 16;
        outH = 32;
        break;
    case SpriteDims::S_32X32:
        outW = 32;
        outH = 32;
        break;
    case SpriteDims::S_64X32:
        outW = 64;
        outH = 32;
        break;
    case SpriteDims::S_32X64:
        outW = 32;
        outH = 64;
        break;
    case SpriteDims::S_64X64:
        outW = 64;
        outH = 64;
        break;
    }
}

void decodeBgSize(int sizeEnum, int& outW, int& outH)
{
    switch (sizeEnum)
    {
    case static_cast<int>(Nds::BgSize_R_128x128):
    case static_cast<int>(Nds::BgSize_ER_128x128):
    case static_cast<int>(Nds::BgSize_B8_128x128):
    case static_cast<int>(Nds::BgSize_B16_128x128):
        outW = 128;
        outH = 128;
        break;
    case static_cast<int>(Nds::BgSize_T_512x256):
    case static_cast<int>(Nds::BgSize_B8_512x256):
    case static_cast<int>(Nds::BgSize_B16_512x256):
        outW = 512;
        outH = 256;
        break;
    case static_cast<int>(Nds::BgSize_T_256x512):
        outW = 256;
        outH = 512;
        break;
    case static_cast<int>(Nds::BgSize_R_512x512):
    case static_cast<int>(Nds::BgSize_T_512x512):
    case static_cast<int>(Nds::BgSize_ER_512x512):
    case static_cast<int>(Nds::BgSize_B8_512x512):
    case static_cast<int>(Nds::BgSize_B16_512x512):
        outW = 512;
        outH = 512;
        break;
    default:
        outW = 256;
        outH = 256;
        break;
    }
}

BgFormat ndsBgTypeToFormat(Nds::BgType t)
{
    switch (t)
    {
    case Nds::BgType_Text4bpp:
        return BgFormat::TEXT_4BPP;
    case Nds::BgType_Text8bpp:
        return BgFormat::TEXT_8BPP;
    case Nds::BgType_Rotation:
    case Nds::BgType_ExRotation:
        return BgFormat::EX_ROTATION;
    case Nds::BgType_Bmp8:
        return BgFormat::BMP_8;
    case Nds::BgType_Bmp16:
        return BgFormat::BMP_16;
    default:
        return BgFormat::TEXT_8BPP;
    }
}

inline BgLayerState* bgFromHandle(int handle, int* outScreenIdx = nullptr, int* outLayerIdx = nullptr)
{
    if (handle < 0 || handle >= 8)
    {
        return nullptr;
    }
    const int sIdx = handle / 4;
    const int lIdx = handle % 4;
    if (outScreenIdx != nullptr)
    {
        *outScreenIdx = sIdx;
    }
    if (outLayerIdx != nullptr)
    {
        *outLayerIdx = lIdx;
    }
    return &gScreens[sIdx].bg[lIdx];
}

void compositeBgLayer(const ScreenState& scr, int layerIdx, uint32_t* outRgba)
{
    const BgLayerState& bg = scr.bg[layerIdx];
    if (!bg.active || !bg.visible)
    {
        return;
    }

    const bool isBlendAlpha = (scr.bldcnt & static_cast<uint16_t>(Nds::BlendFlags_BLEND_ALPHA)) != 0;
    const bool layerIsSrc = isBlendAlpha && ((scr.bldcnt & (1u << layerIdx)) != 0);

    if (bg.format == BgFormat::BMP_8)
    {
        if (bg.bitmap.empty())
        {
            return;
        }
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(bg.bitmap.data());
        const size_t maxBytes = bg.bitmap.size() * sizeof(uint16_t);
        for (int y = 0; y < sdl3::kScreenHeight; ++y)
        {
            const int sy = (y + bg.scrollY) & 255;
            for (int x = 0; x < sdl3::kScreenWidth; ++x)
            {
                const int sx = (x + bg.scrollX) & 255;
                const size_t off = static_cast<size_t>(sy) * 256u + static_cast<size_t>(sx);
                if (off >= maxBytes)
                {
                    continue;
                }
                const uint8_t idx = bytes[off];
                if (idx == 0)
                {
                    continue;
                }
                const uint32_t c = rgb555ToRgba(scr.bgPalette[idx]);
                uint32_t& dst = outRgba[y * sdl3::kScreenWidth + x];
                dst = layerIsSrc ? blendRgba(dst, c, scr.eva, scr.evb) : c;
            }
        }
        return;
    }

    if (bg.format == BgFormat::BMP_16)
    {
        if (bg.bitmap.empty())
        {
            return;
        }
        for (int y = 0; y < sdl3::kScreenHeight; ++y)
        {
            const int sy = (y + bg.scrollY) & 255;
            for (int x = 0; x < sdl3::kScreenWidth; ++x)
            {
                const int sx = (x + bg.scrollX) & 255;
                const size_t off = static_cast<size_t>(sy) * 256u + static_cast<size_t>(sx);
                if (off >= bg.bitmap.size())
                {
                    continue;
                }
                const uint16_t raw = bg.bitmap[off];
                if ((raw & 0x8000u) == 0 && raw == 0)
                {
                    continue;
                }
                const uint32_t c = rgb555ToRgba(raw);
                uint32_t& dst = outRgba[y * sdl3::kScreenWidth + x];
                dst = layerIsSrc ? blendRgba(dst, c, scr.eva, scr.evb) : c;
            }
        }
        return;
    }

    if (bg.tiles.empty() || bg.map.empty())
    {
        return;
    }

    const int tilesW = bg.mapWidthPx / 8;
    const int tilesH = bg.mapHeightPx / 8;
    const bool useExtPal = scr.bgExtPaletteEnabled && bg.hasExtPalette;
    const uint16_t* pal = useExtPal ? scr.bgExtPalette[layerIdx].data() : scr.bgPalette.data();

    double cosA = 1.0;
    double sinA = 0.0;
    double sxFactor = 1.0;
    double syFactor = 1.0;
    if (bg.format == BgFormat::EX_ROTATION && bg.hasAffine)
    {
        const double rad = (static_cast<double>(bg.rotAngle) * 2.0 * kPi) / 32768.0;
        cosA = std::cos(rad);
        sinA = std::sin(rad);
        sxFactor = static_cast<double>(bg.scaleX) / 256.0;
        syFactor = static_cast<double>(bg.scaleY) / 256.0;
    }

    for (int y = 0; y < sdl3::kScreenHeight; ++y)
    {
        for (int x = 0; x < sdl3::kScreenWidth; ++x)
        {
            int srcX = 0;
            int srcY = 0;
            if (bg.format == BgFormat::EX_ROTATION && bg.hasAffine)
            {
                const double dx = static_cast<double>(x - bg.centerX);
                const double dy = static_cast<double>(y - bg.centerY);
                srcX = static_cast<int>(std::floor((dx * cosA - dy * sinA) * sxFactor + bg.centerX + bg.scrollX));
                srcY = static_cast<int>(std::floor((dx * sinA + dy * cosA) * syFactor + bg.centerY + bg.scrollY));
                if (srcX < 0 || srcX >= bg.mapWidthPx || srcY < 0 || srcY >= bg.mapHeightPx)
                {
                    continue;
                }
            }
            else
            {
                srcX = (x + bg.scrollX) % bg.mapWidthPx;
                srcY = (y + bg.scrollY) % bg.mapHeightPx;
                if (srcX < 0)
                {
                    srcX += bg.mapWidthPx;
                }
                if (srcY < 0)
                {
                    srcY += bg.mapHeightPx;
                }
            }

            const int tx = srcX / 8;
            const int ty = srcY / 8;
            int mapIdx = 0;
            if (bg.format == BgFormat::EX_ROTATION)
            {
                mapIdx = ty * tilesW + tx;
            }
            else
            {
                // NDS text BG screenblocks are 32x32 tiles each
                const int sbX = tx / 32;
                const int sbY = ty / 32;
                const int sbCols = tilesW / 32;
                const int sbIndex = sbY * sbCols + sbX;
                mapIdx = sbIndex * 1024 + (ty % 32) * 32 + (tx % 32);
            }
            if (mapIdx < 0 || static_cast<size_t>(mapIdx) >= bg.map.size())
            {
                continue;
            }

            const uint16_t entry = bg.map[static_cast<size_t>(mapIdx)];
            const uint32_t tileId = entry & 0x03FFu;
            const bool hflip = (entry & 0x0400u) != 0;
            const bool vflip = (entry & 0x0800u) != 0;
            const uint32_t palBank = (entry >> 12) & 0x0Fu;

            const int px = hflip ? (7 - (srcX & 7)) : (srcX & 7);
            const int py = vflip ? (7 - (srcY & 7)) : (srcY & 7);

            uint8_t colorIdx = 0;
            if (bg.format == BgFormat::TEXT_4BPP)
            {
                const size_t byteOff = static_cast<size_t>(tileId) * 32u + static_cast<size_t>(py) * 4u + (px >> 1);
                if (byteOff >= bg.tiles.size())
                {
                    continue;
                }
                const uint8_t b = bg.tiles[byteOff];
                const uint8_t nib = ((px & 1) == 0) ? (b & 0x0Fu) : ((b >> 4) & 0x0Fu);
                if (nib == 0)
                {
                    continue;
                }
                colorIdx = static_cast<uint8_t>(palBank * 16u + nib);
            }
            else
            {
                const size_t byteOff = static_cast<size_t>(tileId) * 64u + static_cast<size_t>(py) * 8u + px;
                if (byteOff >= bg.tiles.size())
                {
                    continue;
                }
                colorIdx = bg.tiles[byteOff];
                if (colorIdx == 0)
                {
                    continue;
                }
            }

            const uint32_t c = rgb555ToRgba(pal[colorIdx]);
            uint32_t& dst = outRgba[y * sdl3::kScreenWidth + x];
            dst = layerIsSrc ? blendRgba(dst, c, scr.eva, scr.evb) : c;
        }
    }
}

void compositeSprite(const ScreenState& scr, const SpriteSlotState& slot, uint32_t* outRgba)
{
    if (!slot.active || slot.desc.hidden || slot.desc.gfx == nullptr)
    {
        return;
    }
    const auto* buf = static_cast<const SpriteTileBuffer*>(slot.desc.gfx);
    if (buf->data.empty())
    {
        return;
    }

    int spW = 32;
    int spH = 32;
    dimsToPixels(slot.desc.dims, spW, spH);
    const int tilesPerRow = spW / 8;

    const bool isAffine = slot.desc.affineIndex >= 0 && slot.desc.affineIndex < 32;
    const int boxW = (isAffine && slot.desc.sizeDouble) ? (spW * 2) : spW;
    const int boxH = (isAffine && slot.desc.sizeDouble) ? (spH * 2) : spH;

    double cosA = 1.0;
    double sinA = 0.0;
    double sxFactor = 1.0;
    double syFactor = 1.0;
    if (isAffine)
    {
        const AffineMatrixState& aff = scr.affine[static_cast<size_t>(slot.desc.affineIndex)];
        const double rad = (static_cast<double>(aff.angle) * 2.0 * kPi) / 32768.0;
        cosA = std::cos(rad);
        sinA = std::sin(rad);
        sxFactor = static_cast<double>(aff.sx) / 256.0;
        syFactor = static_cast<double>(aff.sy) / 256.0;
    }

    const bool isBlendAlpha = (scr.bldcnt & static_cast<uint16_t>(Nds::BlendFlags_BLEND_ALPHA)) != 0;
    const bool spriteIsSrc =
        slot.blended || (isBlendAlpha && ((scr.bldcnt & static_cast<uint16_t>(Nds::BlendFlags_SPRITE_SRC)) != 0));

    for (int ly = 0; ly < boxH; ++ly)
    {
        const int screenY = slot.desc.y + ly;
        if (screenY < 0 || screenY >= sdl3::kScreenHeight)
        {
            continue;
        }
        for (int lx = 0; lx < boxW; ++lx)
        {
            const int screenX = slot.desc.x + lx;
            if (screenX < 0 || screenX >= sdl3::kScreenWidth)
            {
                continue;
            }

            int srcX = lx;
            int srcY = ly;
            if (isAffine)
            {
                const double dx = static_cast<double>(lx) - static_cast<double>(boxW) * 0.5;
                const double dy = static_cast<double>(ly) - static_cast<double>(boxH) * 0.5;
                srcX =
                    static_cast<int>(std::floor((dx * cosA + dy * sinA) * sxFactor + static_cast<double>(spW) * 0.5));
                srcY =
                    static_cast<int>(std::floor((-dx * sinA + dy * cosA) * syFactor + static_cast<double>(spH) * 0.5));
                if (srcX < 0 || srcX >= spW || srcY < 0 || srcY >= spH)
                {
                    continue;
                }
            }
            else
            {
                if (slot.desc.hflip)
                {
                    srcX = (spW - 1) - srcX;
                }
                if (slot.desc.vflip)
                {
                    srcY = (spH - 1) - srcY;
                }
            }

            const int tileX = srcX / 8;
            const int tileY = srcY / 8;
            const int tileIdx = tileY * tilesPerRow + tileX;
            const int px = srcX & 7;
            const int py = srcY & 7;

            uint8_t colorIdx = 0;
            if (slot.desc.depth == SpriteColorDepth::COLOR_16)
            {
                const size_t off = static_cast<size_t>(tileIdx) * 32u + static_cast<size_t>(py) * 4u + (px >> 1);
                if (off >= buf->data.size())
                {
                    continue;
                }
                const uint8_t b = buf->data[off];
                const uint8_t nib = ((px & 1) == 0) ? (b & 0x0Fu) : ((b >> 4) & 0x0Fu);
                if (nib == 0)
                {
                    continue;
                }
                colorIdx = static_cast<uint8_t>((slot.desc.paletteSlot & 0x0Fu) * 16u + nib);
            }
            else
            {
                const size_t off = static_cast<size_t>(tileIdx) * 64u + static_cast<size_t>(py) * 8u + px;
                if (off >= buf->data.size())
                {
                    continue;
                }
                colorIdx = buf->data[off];
                if (colorIdx == 0)
                {
                    continue;
                }
            }

            const uint32_t c = rgb555ToRgba(scr.spritePalette[colorIdx]);
            uint32_t& dst = outRgba[screenY * sdl3::kScreenWidth + screenX];
            dst = spriteIsSrc ? blendRgba(dst, c, scr.eva, scr.evb) : c;
        }
    }
}

void applyBrightness(int8_t level, uint32_t* outRgba)
{
    if (level == 0)
    {
        return;
    }
    const int clamped = std::clamp<int>(level, -16, 16);
    const uint32_t factor = static_cast<uint32_t>(clamped < 0 ? -clamped : clamped);
    const bool toWhite = clamped > 0;
    const size_t count = static_cast<size_t>(sdl3::kScreenWidth) * static_cast<size_t>(sdl3::kScreenHeight);
    for (size_t i = 0; i < count; ++i)
    {
        const uint32_t px = outRgba[i];
        uint32_t r = px & 0xFFu;
        uint32_t g = (px >> 8) & 0xFFu;
        uint32_t b = (px >> 16) & 0xFFu;
        if (toWhite)
        {
            r = r + (((255u - r) * factor) >> 4);
            g = g + (((255u - g) * factor) >> 4);
            b = b + (((255u - b) * factor) >> 4);
        }
        else
        {
            r = r - ((r * factor) >> 4);
            g = g - ((g * factor) >> 4);
            b = b - ((b * factor) >> 4);
        }
        outRgba[i] = r | (g << 8) | (b << 16) | 0xFF000000u;
    }
}
} // namespace

namespace sdl3
{
void compositeScreen2D(int screenIndex, uint32_t* outRgba, const uint32_t* bg0Pixels3D)
{
    if (screenIndex < 0 || screenIndex > 1 || outRgba == nullptr)
    {
        return;
    }
    const ScreenState& scr = gScreens[screenIndex];
    const uint32_t backdrop = rgb555ToRgba(scr.bgPalette[0]);
    const size_t totalPx = static_cast<size_t>(kScreenWidth) * static_cast<size_t>(kScreenHeight);
    std::fill(outRgba, outRgba + totalPx, backdrop);

    for (int prio = 3; prio >= 0; --prio)
    {
        for (int layer = 3; layer >= 0; --layer)
        {
            if (layer == 0 && screenIndex == 0 && bg0Pixels3D != nullptr && scr.bg0Priority3D == prio)
            {
                for (size_t i = 0; i < totalPx; ++i)
                {
                    const uint32_t p3d = bg0Pixels3D[i];
                    if ((p3d >> 24) > 0)
                    {
                        outRgba[i] = p3d | 0xFF000000u;
                    }
                }
            }
            if (scr.bg[layer].active && scr.bg[layer].priority == prio)
            {
                compositeBgLayer(scr, layer, outRgba);
            }
        }

        for (int oam = 127; oam >= 0; --oam)
        {
            const SpriteSlotState& sp = scr.sprites[static_cast<size_t>(oam)];
            if (sp.active && !sp.desc.hidden && sp.desc.priority == prio)
            {
                compositeSprite(scr, sp, outRgba);
            }
        }
    }

    applyBrightness(scr.brightness, outRgba);
}
} // namespace sdl3

SpriteDims resolveSpriteDims(int w, int h, int fallbackSquare)
{
    if (w <= 0 || h <= 0)
    {
        w = fallbackSquare;
        h = fallbackSquare;
    }
    if (w == 8 && h == 8)
    {
        return SpriteDims::S_8X8;
    }
    if (w == 16 && h == 8)
    {
        return SpriteDims::S_16X8;
    }
    if (w == 8 && h == 16)
    {
        return SpriteDims::S_8X16;
    }
    if (w == 16 && h == 16)
    {
        return SpriteDims::S_16X16;
    }
    if (w == 32 && h == 16)
    {
        return SpriteDims::S_32X16;
    }
    if (w == 16 && h == 32)
    {
        return SpriteDims::S_16X32;
    }
    if (w == 32 && h == 32)
    {
        return SpriteDims::S_32X32;
    }
    if (w == 64 && h == 32)
    {
        return SpriteDims::S_64X32;
    }
    if (w == 32 && h == 64)
    {
        return SpriteDims::S_32X64;
    }
    if (w == 64 && h == 64)
    {
        return SpriteDims::S_64X64;
    }
    return SpriteDims::S_32X32;
}

SpriteDims resolveSpriteDimsFromNdsSize(int ndsSizeEnum)
{
    switch (ndsSizeEnum)
    {
    case static_cast<int>(Nds::SpriteSizeMode_Size_8x8):
        return SpriteDims::S_8X8;
    case static_cast<int>(Nds::SpriteSizeMode_Size_16x16):
        return SpriteDims::S_16X16;
    case static_cast<int>(Nds::SpriteSizeMode_Size_32x32):
        return SpriteDims::S_32X32;
    case static_cast<int>(Nds::SpriteSizeMode_Size_64x64):
        return SpriteDims::S_64X64;
    default:
        return SpriteDims::S_32X32;
    }
}

void configureSceneGraphics(const Scenes::GraphicsData* gfx, int outBgHandles[8])
{
    for (int i = 0; i < 8; ++i)
    {
        outBgHandles[i] = -1;
    }
    if (gfx == nullptr)
    {
        return;
    }

    gScreens[0].bgExtPaletteEnabled = gfx->bg_ext_palette_enable();
    gScreens[1].bgExtPaletteEnabled = gfx->bg_ext_palette_enable_sub();

    if (const auto* bgInits = gfx->bg_init())
    {
        for (const auto* bgCfg : *bgInits)
        {
            if (bgCfg != nullptr && bgCfg->layer() >= 0 && bgCfg->layer() < 4 && bgCfg->type() != Nds::BgType_None &&
                bgCfg->size() != Nds::BgSize_None)
            {
                outBgHandles[bgCfg->layer()] = initBg(Screen::MAIN,
                                                      static_cast<uint8_t>(bgCfg->layer()),
                                                      ndsBgTypeToFormat(bgCfg->type()),
                                                      static_cast<int>(bgCfg->size()),
                                                      bgCfg->map_base(),
                                                      bgCfg->tile_base());
            }
        }
    }

    if (const auto* bgInitsSub = gfx->bg_init_sub())
    {
        for (const auto* bgCfg : *bgInitsSub)
        {
            if (bgCfg != nullptr && bgCfg->layer() >= 0 && bgCfg->layer() < 4 && bgCfg->type() != Nds::BgType_None &&
                bgCfg->size() != Nds::BgSize_None)
            {
                outBgHandles[4 + bgCfg->layer()] = initBg(Screen::SUB,
                                                          static_cast<uint8_t>(bgCfg->layer()),
                                                          ndsBgTypeToFormat(bgCfg->type()),
                                                          static_cast<int>(bgCfg->size()),
                                                          bgCfg->map_base(),
                                                          bgCfg->tile_base());
            }
        }
    }

    if (const auto* bgPriorities = gfx->bg_set_priority())
    {
        for (const auto* prio : *bgPriorities)
        {
            if (prio == nullptr || prio->bg_id() < 0 || prio->bg_id() >= 8)
            {
                continue;
            }
            if (outBgHandles[prio->bg_id()] >= 0)
            {
                setBgPriority(outBgHandles[prio->bg_id()], static_cast<uint8_t>(prio->priority()));
            }
            else if (prio->bg_id() == 0)
            {
                gScreens[0].bg0Priority3D = static_cast<uint8_t>(prio->priority());
            }
        }
    }

    if (gfx->backdrop_color() != 0)
    {
        setBackdropColor(Screen::MAIN, gfx->backdrop_color());
    }
    if (gfx->backdrop_color_sub() != 0)
    {
        setBackdropColor(Screen::SUB, gfx->backdrop_color_sub());
    }
    if (gfx->initial_bldcnt() != 0)
    {
        setBlend(Screen::MAIN,
                 static_cast<uint16_t>(gfx->initial_bldcnt()),
                 static_cast<uint8_t>(gfx->initial_bldalpha_eva()),
                 static_cast<uint8_t>(gfx->initial_bldalpha_evb()));
    }
    if (gfx->initial_bldcnt_sub() != 0)
    {
        setBlend(Screen::SUB,
                 static_cast<uint16_t>(gfx->initial_bldcnt_sub()),
                 static_cast<uint8_t>(gfx->initial_bldalpha_sub_eva()),
                 static_cast<uint8_t>(gfx->initial_bldalpha_sub_evb()));
    }
    if (const auto* brightness = gfx->set_brightness();
        brightness != nullptr && brightness->screen() != Nds::ScreenTarget_None)
    {
        setBrightness(static_cast<Screen>(brightness->screen()), static_cast<int8_t>(brightness->level()));
    }
}

int initBg(Screen screen, uint8_t layer, BgFormat format, int sizeEnum, int, int)
{
    if (layer >= 4)
    {
        return -1;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    BgLayerState& bg = gScreens[sIdx].bg[layer];
    bg = BgLayerState{};
    bg.active = true;
    bg.visible = true;
    bg.format = format;
    decodeBgSize(sizeEnum, bg.mapWidthPx, bg.mapHeightPx);
    if (format == BgFormat::BMP_8)
    {
        bg.bitmap.assign(256u * 256u / 2u, 0);
    }
    else if (format == BgFormat::BMP_16)
    {
        bg.bitmap.assign(256u * 256u, 0);
    }
    return sIdx * 4 + layer;
}

void uploadBgTiles(int bgHandle, const void* tiles, uint32_t len)
{
    BgLayerState* bg = bgFromHandle(bgHandle);
    if (bg == nullptr || tiles == nullptr || len == 0)
    {
        return;
    }
    if (bg->format == BgFormat::BMP_8 || bg->format == BgFormat::BMP_16)
    {
        const size_t dstBytes = bg->bitmap.size() * sizeof(uint16_t);
        std::memcpy(bg->bitmap.data(), tiles, std::min<size_t>(len, dstBytes));
    }
    else
    {
        bg->tiles.resize(len);
        std::memcpy(bg->tiles.data(), tiles, len);
    }
}

void uploadBgMap(int bgHandle, const void* map, uint32_t len)
{
    BgLayerState* bg = bgFromHandle(bgHandle);
    if (bg == nullptr || map == nullptr || len == 0)
    {
        return;
    }
    const size_t words = (len + 1u) / 2u;
    if (bg->map.size() < words)
    {
        bg->map.resize(words, 0);
    }
    std::memcpy(bg->map.data(), map, len);
}

void clearBgMap(int bgHandle, uint32_t bytes)
{
    BgLayerState* bg = bgFromHandle(bgHandle);
    if (bg == nullptr || bytes == 0)
    {
        return;
    }
    const size_t words = (bytes + 1u) / 2u;
    bg->map.assign(std::max(bg->map.size(), words), 0);
}

void uploadBgPalette(Screen screen, const void* pal, uint32_t len, int extSlot)
{
    if (pal == nullptr || len == 0)
    {
        return;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    const size_t copyBytes = std::min<size_t>(len, 256u * sizeof(uint16_t));
    if (extSlot >= 0 && extSlot < 4)
    {
        std::memcpy(gScreens[sIdx].bgExtPalette[static_cast<size_t>(extSlot)].data(), pal, copyBytes);
        gScreens[sIdx].bg[extSlot].hasExtPalette = true;
    }
    else
    {
        std::memcpy(gScreens[sIdx].bgPalette.data(), pal, copyBytes);
    }
}

void setBgPaletteColor(Screen screen, uint8_t index, uint16_t rgb555)
{
    if (screen == Screen::MAIN || screen == Screen::BOTH)
    {
        gScreens[0].bgPalette[index] = rgb555;
    }
    if (screen == Screen::SUB || screen == Screen::BOTH)
    {
        gScreens[1].bgPalette[index] = rgb555;
    }
}

void setBgVisible(int bgHandle, bool visible)
{
    if (BgLayerState* bg = bgFromHandle(bgHandle))
    {
        bg->visible = visible;
    }
}

void setBgPriority(int bgHandle, uint8_t priority)
{
    if (BgLayerState* bg = bgFromHandle(bgHandle))
    {
        bg->priority = priority & 3u;
    }
}

void setBgScroll(int bgHandle, int x, int y)
{
    if (BgLayerState* bg = bgFromHandle(bgHandle))
    {
        bg->scrollX = x;
        bg->scrollY = y;
    }
}

void setBgCenter(int bgHandle, int x, int y)
{
    if (BgLayerState* bg = bgFromHandle(bgHandle))
    {
        bg->centerX = x;
        bg->centerY = y;
    }
}

void setBgRotateScale(int bgHandle, int16_t angle, int sx, int sy)
{
    if (BgLayerState* bg = bgFromHandle(bgHandle))
    {
        bg->rotAngle = angle;
        bg->scaleX = sx;
        bg->scaleY = sy;
        bg->hasAffine = true;
    }
}

uint16_t* getBitmapSurface(int bgHandle)
{
    BgLayerState* bg = bgFromHandle(bgHandle);
    if (bg == nullptr || bg->bitmap.empty())
    {
        return nullptr;
    }
    return bg->bitmap.data();
}

void clearBitmapSurface(int bgHandle, uint32_t bytes)
{
    BgLayerState* bg = bgFromHandle(bgHandle);
    if (bg == nullptr || bg->bitmap.empty() || bytes == 0)
    {
        return;
    }
    const size_t maxBytes = bg->bitmap.size() * sizeof(uint16_t);
    std::memset(bg->bitmap.data(), 0, std::min<size_t>(bytes, maxBytes));
}

void setBrightness(Screen screen, int8_t level)
{
    if (screen == Screen::MAIN || screen == Screen::BOTH)
    {
        gScreens[0].brightness = level;
    }
    if (screen == Screen::SUB || screen == Screen::BOTH)
    {
        gScreens[1].brightness = level;
    }
}

void setBlend(Screen screen, uint16_t bldcnt, uint8_t eva, uint8_t evb)
{
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    gScreens[sIdx].bldcnt = bldcnt;
    gScreens[sIdx].eva = eva;
    gScreens[sIdx].evb = evb;
}

void setBlendAlpha(Screen screen, uint8_t eva, uint8_t evb)
{
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    gScreens[sIdx].eva = eva;
    gScreens[sIdx].evb = evb;
}

void commitDisplay2D()
{
}

void setBackdropColor(Screen screen, uint16_t rgb555)
{
    setBgPaletteColor(screen, 0, rgb555);
}

int initVideoDisplay(uint8_t bpp)
{
    resetDisplay2D();
    return initBg(Screen::MAIN,
                  3,
                  (bpp == 1) ? BgFormat::BMP_8 : BgFormat::BMP_16,
                  static_cast<int>(bpp == 1 ? Nds::BgSize_B8_256x256 : Nds::BgSize_B16_256x256),
                  0,
                  0);
}

void resetDisplay2D()
{
    for (int s = 0; s < 2; ++s)
    {
        gScreens[s] = ScreenState{};
        gScreens[s].brightness = -16;
    }
}

SpriteGfxHandle allocSpriteGfx(Screen, SpriteDims dims, SpriteColorDepth depth)
{
    auto* buf = new SpriteTileBuffer{};
    buf->dims = dims;
    buf->depth = depth;
    return buf;
}

void freeSpriteGfx(Screen, SpriteGfxHandle gfx)
{
    delete static_cast<SpriteTileBuffer*>(gfx);
}

void uploadSpriteTiles(SpriteGfxHandle gfx, const void* tiles, uint32_t len)
{
    if (gfx == nullptr || tiles == nullptr || len == 0)
    {
        return;
    }
    auto* buf = static_cast<SpriteTileBuffer*>(gfx);
    buf->data.resize(len);
    std::memcpy(buf->data.data(), tiles, len);
}

void uploadSpritePalette(Screen screen, const void* pal, uint32_t len, uint8_t slot16, bool is256Color)
{
    if (pal == nullptr || len == 0)
    {
        return;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    if (is256Color)
    {
        const size_t copyBytes = std::min<size_t>(len, 256u * sizeof(uint16_t));
        std::memcpy(gScreens[sIdx].spritePalette.data(), pal, copyBytes);
    }
    else if (slot16 < 16)
    {
        const size_t copyBytes = std::min<size_t>(len, 16u * sizeof(uint16_t));
        std::memcpy(gScreens[sIdx].spritePalette.data() + static_cast<size_t>(slot16) * 16u, pal, copyBytes);
    }
}

void clearSpritePaletteSlot(Screen screen, uint8_t slot16)
{
    if (slot16 >= 16)
    {
        return;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    std::memset(gScreens[sIdx].spritePalette.data() + static_cast<size_t>(slot16) * 16u, 0, 16u * sizeof(uint16_t));
}

void setSpriteAffine(Screen screen, uint8_t slot, int16_t angle, int sx, int sy)
{
    if (slot >= 32)
    {
        return;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    gScreens[sIdx].affine[slot] = AffineMatrixState{angle, sx, sy};
}

void setSprite(Screen screen, int oamIndex, const SpriteDrawDesc& desc)
{
    if (oamIndex < 0 || oamIndex >= 128)
    {
        return;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    auto& slot = gScreens[sIdx].sprites[static_cast<size_t>(oamIndex)];
    slot.active = true;
    slot.desc = desc;
}

void setSpriteXY(Screen screen, int oamIndex, int16_t x, int16_t y)
{
    if (oamIndex < 0 || oamIndex >= 128)
    {
        return;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    auto& slot = gScreens[sIdx].sprites[static_cast<size_t>(oamIndex)];
    slot.desc.x = x;
    slot.desc.y = y;
}

void setSpriteHidden(Screen screen, int oamIndex, bool hidden)
{
    if (oamIndex < 0 || oamIndex >= 128)
    {
        return;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    gScreens[sIdx].sprites[static_cast<size_t>(oamIndex)].desc.hidden = hidden;
}

void setSpriteBlended(Screen screen, int oamIndex, bool blended)
{
    if (oamIndex < 0 || oamIndex >= 128)
    {
        return;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    gScreens[sIdx].sprites[static_cast<size_t>(oamIndex)].blended = blended;
}

void clearSprite(Screen screen, int oamIndex)
{
    if (oamIndex < 0 || oamIndex >= 128)
    {
        return;
    }
    const int sIdx = (screen == Screen::SUB) ? 1 : 0;
    gScreens[sIdx].sprites[static_cast<size_t>(oamIndex)] = SpriteSlotState{};
}

void clearSprites(Screen screen, int startIndex, int count)
{
    if (startIndex < 0 || count <= 0)
    {
        return;
    }
    const int end = std::min(128, startIndex + count);
    for (int i = startIndex; i < end; ++i)
    {
        clearSprite(screen, i);
    }
}

} // namespace aegis::hal
