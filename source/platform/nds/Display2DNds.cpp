/**
 * @file    Display2DNds.cpp
 * @brief   Nintendo DS (libnds) implementation of aegis::hal::Display2D.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Display2D.hpp"

#include <nds.h>

namespace aegis::hal
{
namespace
{
BgType toLibndsBgType(BgFormat fmt)
{
    switch (fmt)
    {
    case BgFormat::TEXT_4BPP:
        return BgType_Text4bpp;
    case BgFormat::TEXT_8BPP:
        return BgType_Text8bpp;
    case BgFormat::EX_ROTATION:
        return BgType_ExRotation;
    case BgFormat::BMP_8:
        return BgType_Bmp8;
    case BgFormat::BMP_16:
        return BgType_Bmp16;
    }
    return BgType_Text4bpp;
}

SpriteSize toLibndsSpriteSize(SpriteDims dims)
{
    switch (dims)
    {
    case SpriteDims::S_8X8:
        return SpriteSize_8x8;
    case SpriteDims::S_16X8:
        return SpriteSize_16x8;
    case SpriteDims::S_8X16:
        return SpriteSize_8x16;
    case SpriteDims::S_16X16:
        return SpriteSize_16x16;
    case SpriteDims::S_32X16:
        return SpriteSize_32x16;
    case SpriteDims::S_16X32:
        return SpriteSize_16x32;
    case SpriteDims::S_32X32:
        return SpriteSize_32x32;
    case SpriteDims::S_64X32:
        return SpriteSize_64x32;
    case SpriteDims::S_32X64:
        return SpriteSize_32x64;
    case SpriteDims::S_64X64:
        return SpriteSize_64x64;
    }
    return SpriteSize_32x32;
}

SpriteColorFormat toLibndsColorFormat(SpriteColorDepth depth)
{
    return (depth == SpriteColorDepth::COLOR_256) ? SpriteColorFormat_256Color : SpriteColorFormat_16Color;
}

OamState* oamFor(Screen screen)
{
    return (screen == Screen::SUB) ? &oamSub : &oamMain;
}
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
    case SpriteSize_8x8:
        return SpriteDims::S_8X8;
    case SpriteSize_16x8:
        return SpriteDims::S_16X8;
    case SpriteSize_8x16:
        return SpriteDims::S_8X16;
    case SpriteSize_16x16:
        return SpriteDims::S_16X16;
    case SpriteSize_32x16:
        return SpriteDims::S_32X16;
    case SpriteSize_16x32:
        return SpriteDims::S_16X32;
    case SpriteSize_32x32:
        return SpriteDims::S_32X32;
    case SpriteSize_64x32:
        return SpriteDims::S_64X32;
    case SpriteSize_32x64:
        return SpriteDims::S_32X64;
    case SpriteSize_64x64:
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

    if (gfx->video_set_mode() != Nds::VideoMode_None)
    {
        videoSetMode(static_cast<uint32_t>(gfx->video_set_mode()) | static_cast<uint32_t>(gfx->video_display_flags()));
    }
    if (gfx->video_set_mode_sub() != Nds::VideoMode_None)
    {
        videoSetModeSub(static_cast<uint32_t>(gfx->video_set_mode_sub()) |
                        static_cast<uint32_t>(gfx->video_display_flags_sub()));
    }

    if (gfx->vram_set_bank_a() != Nds::VramBankA_None)
    {
        vramSetBankA(static_cast<VRAM_A_TYPE>(gfx->vram_set_bank_a()));
    }
    if (gfx->vram_set_bank_b() != Nds::VramBankB_None)
    {
        vramSetBankB(static_cast<VRAM_B_TYPE>(gfx->vram_set_bank_b()));
    }
    if (gfx->vram_set_bank_c() != Nds::VramBankC_None)
    {
        vramSetBankC(static_cast<VRAM_C_TYPE>(gfx->vram_set_bank_c()));
    }
    if (gfx->vram_set_bank_d() != Nds::VramBankD_None)
    {
        vramSetBankD(static_cast<VRAM_D_TYPE>(gfx->vram_set_bank_d()));
    }
    if (gfx->vram_set_bank_e() != Nds::VramBankE_None)
    {
        vramSetBankE(static_cast<VRAM_E_TYPE>(gfx->vram_set_bank_e()));
    }
    if (gfx->vram_set_bank_f() != Nds::VramBankF_None)
    {
        vramSetBankF(static_cast<VRAM_F_TYPE>(gfx->vram_set_bank_f()));
    }
    if (gfx->vram_set_bank_g() != Nds::VramBankG_None)
    {
        vramSetBankG(static_cast<VRAM_G_TYPE>(gfx->vram_set_bank_g()));
    }
    if (gfx->vram_set_bank_h() != Nds::VramBankH_None)
    {
        vramSetBankH(static_cast<VRAM_H_TYPE>(gfx->vram_set_bank_h()));
    }
    if (gfx->vram_set_bank_i() != Nds::VramBankI_None)
    {
        vramSetBankI(static_cast<VRAM_I_TYPE>(gfx->vram_set_bank_i()));
    }

    if (gfx->bg_ext_palette_enable())
    {
        bgExtPaletteEnable();
    }
    if (gfx->bg_ext_palette_enable_sub())
    {
        bgExtPaletteEnableSub();
    }
    if (gfx->oam_main_mapping() != Nds::OamMapping_None)
    {
        oamInit(&oamMain, static_cast<SpriteMapping>(gfx->oam_main_mapping()), gfx->oam_main_ext_palette());
    }
    if (gfx->oam_sub_mapping() != Nds::OamMapping_None)
    {
        oamInit(&oamSub, static_cast<SpriteMapping>(gfx->oam_sub_mapping()), gfx->oam_sub_ext_palette());
    }

    if (const auto* bgInits = gfx->bg_init())
    {
        for (const auto* bgCfg : *bgInits)
        {
            if (bgCfg != nullptr && bgCfg->layer() >= 0 && bgCfg->layer() < 4 && bgCfg->type() != Nds::BgType_None &&
                bgCfg->size() != Nds::BgSize_None)
            {
                outBgHandles[bgCfg->layer()] = bgInit(bgCfg->layer(),
                                                      static_cast<BgType>(bgCfg->type()),
                                                      static_cast<BgSize>(bgCfg->size()),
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
                outBgHandles[4 + bgCfg->layer()] = bgInitSub(bgCfg->layer(),
                                                             static_cast<BgType>(bgCfg->type()),
                                                             static_cast<BgSize>(bgCfg->size()),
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
                bgSetPriority(outBgHandles[prio->bg_id()], static_cast<unsigned int>(prio->priority()));
            }
            else if (prio->bg_id() == 0)
            {
                bgSetPriority(0, static_cast<unsigned int>(prio->priority()));
            }
        }
    }

    if (gfx->backdrop_color() != 0)
    {
        ::setBackdropColor(gfx->backdrop_color());
    }
    if (gfx->backdrop_color_sub() != 0)
    {
        ::setBackdropColorSub(gfx->backdrop_color_sub());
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
        ::setBrightness(static_cast<int>(brightness->screen()), brightness->level());
    }
}

int initBg(Screen screen, uint8_t layer, BgFormat format, int sizeEnum, int mapBase, int tileBase)
{
    if (screen == Screen::SUB)
    {
        return bgInitSub(layer, toLibndsBgType(format), static_cast<BgSize>(sizeEnum), mapBase, tileBase);
    }
    return bgInit(layer, toLibndsBgType(format), static_cast<BgSize>(sizeEnum), mapBase, tileBase);
}

void uploadBgTiles(int bgHandle, const void* tiles, uint32_t len)
{
    if (bgHandle >= 0 && tiles != nullptr && len > 0)
    {
        dmaCopy(tiles, bgGetGfxPtr(bgHandle), len);
    }
}

void uploadBgMap(int bgHandle, const void* map, uint32_t len)
{
    if (bgHandle >= 0 && map != nullptr && len > 0)
    {
        dmaCopy(map, bgGetMapPtr(bgHandle), len);
    }
}

void clearBgMap(int bgHandle, uint32_t bytes)
{
    if (bgHandle >= 0 && bytes > 0)
    {
        dmaFillHalfWords(0, bgGetMapPtr(bgHandle), bytes);
    }
}

void uploadBgPalette(Screen screen, const void* pal, uint32_t len, int extSlot)
{
    if (pal == nullptr || len == 0)
    {
        return;
    }
    if (screen == Screen::MAIN)
    {
        if (extSlot >= 0 && extSlot < 4)
        {
            vramSetBankE(VRAM_E_LCD);
            dmaCopy(pal, &VRAM_E_EXT_PALETTE[extSlot][0], len);
            vramSetBankE(VRAM_E_BG_EXT_PALETTE);
        }
        else
        {
            dmaCopy(pal, BG_PALETTE, len);
        }
    }
    else
    {
        if (extSlot >= 0 && extSlot < 4)
        {
            vramSetBankH(VRAM_H_LCD);
            dmaCopy(pal, &VRAM_H_EXT_PALETTE[extSlot][0], len);
            vramSetBankH(VRAM_H_SUB_BG_EXT_PALETTE);
        }
        else
        {
            dmaCopy(pal, BG_PALETTE_SUB, len);
        }
    }
}

void setBgPaletteColor(Screen screen, uint8_t index, uint16_t rgb555)
{
    if (screen == Screen::MAIN || screen == Screen::BOTH)
    {
        BG_PALETTE[index] = rgb555;
    }
    if (screen == Screen::SUB || screen == Screen::BOTH)
    {
        BG_PALETTE_SUB[index] = rgb555;
    }
}

void setBgVisible(int bgHandle, bool visible)
{
    if (bgHandle >= 0)
    {
        if (visible)
        {
            bgShow(bgHandle);
        }
        else
        {
            bgHide(bgHandle);
        }
    }
}

void setBgPriority(int bgHandle, uint8_t priority)
{
    if (bgHandle >= 0)
    {
        bgSetPriority(bgHandle, priority);
    }
}

void setBgScroll(int bgHandle, int x, int y)
{
    if (bgHandle >= 0)
    {
        bgSetScroll(bgHandle, x, y);
    }
}

void setBgCenter(int bgHandle, int x, int y)
{
    if (bgHandle >= 0)
    {
        bgSetCenter(bgHandle, x, y);
    }
}

void setBgRotateScale(int bgHandle, int16_t angle, int sx, int sy)
{
    if (bgHandle >= 0)
    {
        bgSetRotateScale(bgHandle, angle, sx, sy);
    }
}

uint16_t* getBitmapSurface(int bgHandle)
{
    return (bgHandle >= 0) ? bgGetGfxPtr(bgHandle) : nullptr;
}

void clearBitmapSurface(int bgHandle, uint32_t bytes)
{
    if (bgHandle >= 0 && bytes > 0)
    {
        dmaFillHalfWords(0, bgGetGfxPtr(bgHandle), bytes);
    }
}

void setBrightness(Screen screen, int8_t level)
{
    ::setBrightness(static_cast<int>(screen), level);
}

void setBlend(Screen screen, uint16_t bldcnt, uint8_t eva, uint8_t evb)
{
    if (screen == Screen::SUB)
    {
        REG_BLDCNT_SUB = bldcnt;
        REG_BLDALPHA_SUB = static_cast<uint16_t>((eva & 31) | ((evb & 31) << 8));
    }
    else
    {
        REG_BLDCNT = bldcnt;
        REG_BLDALPHA = static_cast<uint16_t>((eva & 31) | ((evb & 31) << 8));
    }
}

void setBlendAlpha(Screen screen, uint8_t eva, uint8_t evb)
{
    const uint16_t alpha = static_cast<uint16_t>((eva & 31) | ((evb & 31) << 8));
    if (screen == Screen::SUB)
    {
        REG_BLDALPHA_SUB = alpha;
    }
    else
    {
        REG_BLDALPHA = alpha;
    }
}

void commitDisplay2D()
{
    bgUpdate();
}

void setBackdropColor(Screen screen, uint16_t rgb555)
{
    setBgPaletteColor(screen, 0, rgb555);
}

int initVideoDisplay(uint8_t bpp)
{
    videoSetMode(MODE_5_2D | DISPLAY_BG3_ACTIVE);
    videoSetModeSub(MODE_0_2D);
    vramSetBankA(VRAM_A_MAIN_BG_0x06000000);
    vramSetBankD(VRAM_D_MAIN_BG_0x06020000);
    vramSetBankC(VRAM_C_SUB_BG);

    if (bpp == 1)
    {
        return bgInit(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0);
    }
    bgExtPaletteEnable();
    return bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
}

void resetDisplay2D()
{
    ::setBrightness(3, -16);
    REG_BLDCNT = 0;
    REG_BLDALPHA = 0;
    REG_BLDCNT_SUB = 0;
    REG_BLDALPHA_SUB = 0;
    bgExtPaletteDisable();
    bgExtPaletteDisableSub();
    ::setBackdropColor(RGB15(0, 0, 0));
    ::setBackdropColorSub(RGB15(0, 0, 0));
    oamClear(&oamMain, 0, 0);
    oamClear(&oamSub, 0, 0);
    vramSetPrimaryBanks(VRAM_A_LCD, VRAM_B_LCD, VRAM_C_LCD, VRAM_D_LCD);
    vramSetBanks_EFG(VRAM_E_LCD, VRAM_F_LCD, VRAM_G_LCD);
    vramSetBankH(VRAM_H_LCD);
    vramSetBankI(VRAM_I_LCD);
    dmaFillHalfWords(0, VRAM_A, 0x20000);
    dmaFillHalfWords(0, VRAM_B, 0x20000);
    dmaFillHalfWords(0, VRAM_C, 0x20000);
    dmaFillHalfWords(0, VRAM_D, 0x20000);
    dmaFillHalfWords(0, VRAM_E, 0x10000);
    dmaFillHalfWords(0, VRAM_H, 0x08000);
    dmaFillHalfWords(0, VRAM_I, 0x04000);
}

SpriteGfxHandle allocSpriteGfx(Screen screen, SpriteDims dims, SpriteColorDepth depth)
{
    return oamAllocateGfx(oamFor(screen), toLibndsSpriteSize(dims), toLibndsColorFormat(depth));
}

void freeSpriteGfx(Screen screen, SpriteGfxHandle gfx)
{
    if (gfx != nullptr)
    {
        oamFreeGfx(oamFor(screen), static_cast<uint16_t*>(gfx));
    }
}

void uploadSpriteTiles(SpriteGfxHandle gfx, const void* tiles, uint32_t len)
{
    if (gfx != nullptr && tiles != nullptr && len > 0)
    {
        dmaCopy(tiles, gfx, len);
    }
}

void uploadSpritePalette(Screen screen, const void* pal, uint32_t len, uint8_t slot16, bool is256Color)
{
    if (pal == nullptr || len == 0)
    {
        return;
    }
    uint16_t* dst = (screen == Screen::SUB) ? SPRITE_PALETTE_SUB : SPRITE_PALETTE;
    if (is256Color)
    {
        dmaCopy(pal, dst, len);
    }
    else
    {
        dmaCopy(pal, dst + (static_cast<std::size_t>(slot16) * 16u), 16u * sizeof(uint16_t));
    }
}

void clearSpritePaletteSlot(Screen screen, uint8_t slot16)
{
    if (slot16 < 16)
    {
        uint16_t* dst = (screen == Screen::SUB) ? SPRITE_PALETTE_SUB : SPRITE_PALETTE;
        dmaFillHalfWords(0, dst + (static_cast<std::size_t>(slot16) * 16u), 16u * sizeof(uint16_t));
    }
}

void setSpriteAffine(Screen screen, uint8_t slot, int16_t angle, int sx, int sy)
{
    oamRotateScale(oamFor(screen), slot, angle, sx, sy);
}

void setSprite(Screen screen, int oamIndex, const SpriteDrawDesc& desc)
{
    if (oamIndex < 0 || desc.gfx == nullptr)
    {
        return;
    }
    oamSet(oamFor(screen),
           oamIndex,
           desc.x,
           desc.y,
           desc.priority,
           desc.paletteSlot,
           toLibndsSpriteSize(desc.dims),
           toLibndsColorFormat(desc.depth),
           desc.gfx,
           desc.affineIndex,
           desc.sizeDouble,
           desc.hidden,
           desc.hflip,
           desc.vflip,
           desc.mosaic);
}

void setSpriteXY(Screen screen, int oamIndex, int16_t x, int16_t y)
{
    if (oamIndex >= 0)
    {
        oamSetXY(oamFor(screen), oamIndex, x, y);
    }
}

void setSpriteHidden(Screen screen, int oamIndex, bool hidden)
{
    if (oamIndex >= 0)
    {
        oamSetHidden(oamFor(screen), oamIndex, hidden);
    }
}

void setSpriteBlended(Screen screen, int oamIndex, bool blended)
{
    if (oamIndex < 0)
    {
        return;
    }
    OamState* oam = oamFor(screen);
    if (blended)
    {
        oam->oamMemory[oamIndex].attribute[0] |= ATTR0_TYPE_BLENDED;
    }
    else
    {
        oam->oamMemory[oamIndex].attribute[0] &= ~ATTR0_TYPE_BLENDED;
    }
}

void clearSprite(Screen screen, int oamIndex)
{
    if (oamIndex >= 0)
    {
        oamClearSprite(oamFor(screen), oamIndex);
    }
}

void clearSprites(Screen screen, int startIndex, int count)
{
    if (startIndex >= 0 && count > 0)
    {
        oamClear(oamFor(screen), startIndex, count);
    }
}

} // namespace aegis::hal
