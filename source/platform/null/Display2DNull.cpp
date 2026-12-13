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
uint16_t gBitmapSurfaces[8][256 * 256]{};
uint8_t gDummySpriteSlot = 0;
} // namespace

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

void copyToBitmapSurface(int bgHandle, const void* src, uint32_t bytes)
{
    if (bgHandle >= 0 && bgHandle < 8 && src != nullptr && bytes > 0)
    {
        const uint32_t maxBytes = sizeof(gBitmapSurfaces[bgHandle]);
        std::memcpy(gBitmapSurfaces[bgHandle], src, bytes < maxBytes ? bytes : maxBytes);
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

void waitForDma()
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
