/**
 * @file    Display2DNull.cpp
 * @brief   Headless host-test implementation of aegis::hal::Display2D.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Display2D.hpp"

#include <cstring>

namespace aegis::hal
{
namespace
{
uint16_t gBitmapSurfaces[8][256 * 192 / 2]{};
uint8_t gDummySpriteSlot = 0;
} // namespace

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
    if (const auto* bgInits = gfx->bg_init())
    {
        for (const auto* bgCfg : *bgInits)
        {
            if (bgCfg != nullptr && bgCfg->layer() >= 0 && bgCfg->layer() < 4)
            {
                outBgHandles[bgCfg->layer()] = bgCfg->layer();
            }
        }
    }
    if (const auto* bgInitsSub = gfx->bg_init_sub())
    {
        for (const auto* bgCfg : *bgInitsSub)
        {
            if (bgCfg != nullptr && bgCfg->layer() >= 0 && bgCfg->layer() < 4)
            {
                outBgHandles[4 + bgCfg->layer()] = 4 + bgCfg->layer();
            }
        }
    }
}

int initBg(Screen screen, uint8_t layer, BgFormat, int, int, int)
{
    if (layer >= 4)
    {
        return -1;
    }
    return (screen == Screen::SUB) ? (4 + layer) : layer;
}

void uploadBgTiles(int, const void*, uint32_t)
{
}

void uploadBgMap(int, const void*, uint32_t)
{
}

void clearBgMap(int, uint32_t)
{
}

void uploadBgPalette(Screen, const void*, uint32_t, int)
{
}

void setBgPaletteColor(Screen, uint8_t, uint16_t)
{
}

void setBgVisible(int, bool)
{
}

void setBgPriority(int, uint8_t)
{
}

void setBgScroll(int, int, int)
{
}

void setBgCenter(int, int, int)
{
}

void setBgRotateScale(int, int16_t, int, int)
{
}

uint16_t* getBitmapSurface(int bgHandle)
{
    if (bgHandle < 0 || bgHandle >= 8)
    {
        return nullptr;
    }
    return gBitmapSurfaces[bgHandle];
}

void clearBitmapSurface(int bgHandle, uint32_t bytes)
{
    if (bgHandle >= 0 && bgHandle < 8)
    {
        const uint32_t maxBytes = sizeof(gBitmapSurfaces[bgHandle]);
        std::memset(gBitmapSurfaces[bgHandle], 0, bytes < maxBytes ? bytes : maxBytes);
    }
}

void setBrightness(Screen, int8_t)
{
}

void setBlend(Screen, uint16_t, uint8_t, uint8_t)
{
}

void setBlendAlpha(Screen, uint8_t, uint8_t)
{
}

void commitDisplay2D()
{
}

void setBackdropColor(Screen, uint16_t)
{
}

int initVideoDisplay(uint8_t)
{
    return 3;
}

void resetDisplay2D()
{
    std::memset(gBitmapSurfaces, 0, sizeof(gBitmapSurfaces));
}

SpriteGfxHandle allocSpriteGfx(Screen, SpriteDims, SpriteColorDepth)
{
    return &gDummySpriteSlot;
}

void freeSpriteGfx(Screen, SpriteGfxHandle)
{
}

void uploadSpriteTiles(SpriteGfxHandle, const void*, uint32_t)
{
}

void uploadSpritePalette(Screen, const void*, uint32_t, uint8_t, bool)
{
}

void clearSpritePaletteSlot(Screen, uint8_t)
{
}

void setSpriteAffine(Screen, uint8_t, int16_t, int, int)
{
}

void setSprite(Screen, int, const SpriteDrawDesc&)
{
}

void setSpriteXY(Screen, int, int16_t, int16_t)
{
}

void setSpriteHidden(Screen, int, bool)
{
}

void setSpriteBlended(Screen, int, bool)
{
}

void clearSprite(Screen, int)
{
}

void clearSprites(Screen, int, int)
{
}

} // namespace aegis::hal
