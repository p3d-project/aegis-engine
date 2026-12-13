/**
 * @file    Display2D.hpp
 * @brief   Platform-independent dual-screen 2D backgrounds, palettes, OAM sprites, and bitmap surface HAL.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "scenes_generated.h"
#include <cstdint>

namespace aegis::hal
{

/**
 * @brief Target Nintendo DS / dual-screen display selector.
 */
enum class Screen : uint8_t
{
    MAIN = 1,
    SUB = 2,
    BOTH = 3,
};

/**
 * @brief 2D background layer pixel/tile format.
 */
enum class BgFormat : uint8_t
{
    TEXT_4BPP = 0,
    TEXT_8BPP = 1,
    EX_ROTATION = 2,
    BMP_8 = 3,
    BMP_16 = 4,
};

/**
 * @brief 2D hardware sprite dimensions in pixels.
 */
enum class SpriteDims : uint8_t
{
    S_8X8 = 0,
    S_16X8,
    S_8X16,
    S_16X16,
    S_32X16,
    S_16X32,
    S_32X32,
    S_64X32,
    S_32X64,
    S_64X64,
};

/**
 * @brief 2D hardware sprite palette depth.
 */
enum class SpriteColorDepth : uint8_t
{
    COLOR_16 = 0,
    COLOR_256 = 1,
};

/**
 * @brief Opaque handle to allocated sprite tile memory (VRAM pointer on NDS).
 */
using SpriteGfxHandle = void*;

/**
 * @brief Complete per-sprite draw parameters matching NDS OAM attributes.
 */
struct SpriteDrawDesc
{
    int16_t x = 0;
    int16_t y = 0;
    uint8_t priority = 1;
    uint8_t paletteSlot = 0;
    SpriteDims dims = SpriteDims::S_32X32;
    SpriteColorDepth depth = SpriteColorDepth::COLOR_16;
    SpriteGfxHandle gfx = nullptr;
    int8_t affineIndex = -1;
    bool sizeDouble = false;
    bool hidden = false;
    bool hflip = false;
    bool vflip = false;
    bool mosaic = false;
};

/**
 * @brief Applies a FlatBuffers scene GraphicsData block and populates 8 BG handles (0..3 main, 4..7 sub).
 * @param gfx FlatBuffers GraphicsData table (may be nullptr).
 * @param outBgHandles Output array of 8 BG handles initialized to -1 for unused layers.
 */
void configureSceneGraphics(const Scenes::GraphicsData* gfx, int outBgHandles[8]);

/**
 * @brief Initializes a single 2D background layer on the specified screen.
 * @param screen Target screen (MAIN or SUB).
 * @param layer Layer index 0..3.
 * @param format Background pixel/tile format.
 * @param sizeEnum Raw NDS BgSize enum value (from FlatBuffers or libnds).
 * @param mapBase Map base slot index.
 * @param tileBase Tile base slot index.
 * @return Platform BG handle (>= 0 on success, -1 on failure).
 */
int initBg(Screen screen, uint8_t layer, BgFormat format, int sizeEnum, int mapBase, int tileBase);

/**
 * @brief Uploads tile graphics data to a background layer.
 * @param bgHandle Background handle returned by initBg/configureSceneGraphics.
 * @param tiles Pointer to raw tile bytes.
 * @param len Byte length of tile data.
 */
void uploadBgTiles(int bgHandle, const void* tiles, uint32_t len);

/**
 * @brief Uploads tilemap entries to a background layer.
 * @param bgHandle Background handle.
 * @param map Pointer to raw map bytes.
 * @param len Byte length of map data.
 */
void uploadBgMap(int bgHandle, const void* map, uint32_t len);

/**
 * @brief Zero-fills a background layer's tilemap memory.
 * @param bgHandle Background handle.
 * @param bytes Number of bytes to clear.
 */
void clearBgMap(int bgHandle, uint32_t bytes);

/**
 * @brief Uploads a 15-bit RGB555 palette to main or sub BG palette memory (or extended palette slot).
 * @param screen Target screen (MAIN or SUB).
 * @param pal Pointer to RGB555 palette entries.
 * @param len Byte length of palette data.
 * @param extSlot Extended palette slot (0..3), or -1 for standard BG palette.
 */
void uploadBgPalette(Screen screen, const void* pal, uint32_t len, int extSlot = -1);

/**
 * @brief Uploads a single RGB555 color entry into standard BG palette memory (used by default text palette).
 * @param screen Target screen (MAIN, SUB, or BOTH).
 * @param index Palette entry index (0..255).
 * @param rgb555 15-bit RGB555 color value.
 */
void setBgPaletteColor(Screen screen, uint8_t index, uint16_t rgb555);

/**
 * @brief Shows or hides a background layer.
 * @param bgHandle Background handle.
 * @param visible True to show, false to hide.
 */
void setBgVisible(int bgHandle, bool visible);

/**
 * @brief Sets a background layer's scroll offset in pixels.
 * @param bgHandle Background handle.
 * @param x Horizontal scroll offset.
 * @param y Vertical scroll offset.
 */
void setBgScroll(int bgHandle, int x, int y);

/**
 * @brief Sets an affine/rotation background's center pivot in pixels.
 * @param bgHandle Background handle.
 * @param x Center X coordinate.
 * @param y Center Y coordinate.
 */
void setBgCenter(int bgHandle, int x, int y);

/**
 * @brief Sets an affine/rotation background's rotation angle and scale factors.
 * @param bgHandle Background handle.
 * @param angle NDS 15-bit angle (0..32767 = 0..360 deg).
 * @param sx Horizontal scale in 8.8 fixed point (256 = 1.0).
 * @param sy Vertical scale in 8.8 fixed point (256 = 1.0).
 */
void setBgRotateScale(int bgHandle, int16_t angle, int sx, int sy);

/**
 * @brief Returns a writable pointer to a BMP_8 or BMP_16 background's pixel surface (256px row stride, 256x192 visible region).
 * @param bgHandle Background handle.
 * @return Pointer to uint16_t pixel buffer, or nullptr if invalid.
 */
uint16_t* getBitmapSurface(int bgHandle);

/**
 * @brief Zero-fills a BMP_8 or BMP_16 background's pixel surface.
 * @param bgHandle Background handle.
 * @param bytes Number of bytes to clear.
 */
void clearBitmapSurface(int bgHandle, uint32_t bytes);

/**
 * @brief Copies a raw pixel buffer into a bitmap background surface (DMA on NDS, memcpy on PC/Web/Null).
 * @param bgHandle Background handle returned by initBg() or initVideoDisplay().
 * @param src Pointer to source pixel data.
 * @param bytes Number of bytes to copy.
 */
void copyToBitmapSurface(int bgHandle, const void* src, uint32_t bytes);

/**
 * @brief Sets screen master brightness (-16 = black, 0 = normal, +16 = white).
 * @param screen Target screen (MAIN, SUB, or BOTH).
 * @param level Brightness level in range -16..16.
 */
void setBrightness(Screen screen, int8_t level);

/**
 * @brief Configures hardware alpha blending control and weights.
 * @param screen Target screen (MAIN or SUB).
 * @param bldcnt Blending control bitmask (matching NDS REG_BLDCNT).
 * @param eva Source alpha weight (0..16).
 * @param evb Destination alpha weight (0..16).
 */
void setBlend(Screen screen, uint16_t bldcnt, uint8_t eva, uint8_t evb);

/**
 * @brief Updates only the hardware alpha blending weights without changing BLDCNT.
 * @param screen Target screen (MAIN or SUB).
 * @param eva Source alpha weight (0..16).
 * @param evb Destination alpha weight (0..16).
 */
void setBlendAlpha(Screen screen, uint8_t eva, uint8_t evb);

/**
 * @brief Flushes pending 2D background register updates (bgUpdate on NDS).
 */
void commitDisplay2D();

/**
 * @brief Waits for any in-flight asynchronous VRAM DMA transfer to finish (no-op on PC/Web/Null).
 * @note Must be called before freeing temporary RAM buffers that were recently uploaded via upload*().
 */
void waitForDma();

/**
 * @brief Sets the screen backdrop color (palette index 0).
 * @param screen Target screen (MAIN or SUB).
 * @param rgb555 15-bit RGB555 color value.
 */
void setBackdropColor(Screen screen, uint16_t rgb555);

/**
 * @brief Configures video playback display mode on MAIN screen and returns the video BG handle.
 * @param bpp Bytes per pixel (1 = 8bpp indexed, 2 = 16bpp RGB555).
 * @return Background handle for video frame blitting.
 */
int initVideoDisplay(uint8_t bpp);

/**
 * @brief Resets all 2D backgrounds, palettes, OAM sprites, and blend/brightness state on scene teardown.
 */
void resetDisplay2D();

/**
 * @brief Allocates sprite tile storage for the given dimensions and palette depth.
 * @param screen Target screen (MAIN or SUB).
 * @param dims Sprite pixel dimensions.
 * @param depth 16-color or 256-color palette depth.
 * @return Opaque SpriteGfxHandle, or nullptr on allocation failure.
 */
SpriteGfxHandle allocSpriteGfx(Screen screen, SpriteDims dims, SpriteColorDepth depth);

/**
 * @brief Frees previously allocated sprite tile storage.
 * @param screen Target screen (MAIN or SUB).
 * @param gfx Handle returned by allocSpriteGfx().
 */
void freeSpriteGfx(Screen screen, SpriteGfxHandle gfx);

/**
 * @brief Uploads tile pixel data into an allocated sprite tile handle.
 * @param gfx Target SpriteGfxHandle.
 * @param tiles Pointer to raw tile bytes.
 * @param len Byte length of tile data.
 */
void uploadSpriteTiles(SpriteGfxHandle gfx, const void* tiles, uint32_t len);

/**
 * @brief Uploads a sprite palette to OAM palette memory.
 * @param screen Target screen (MAIN or SUB).
 * @param pal Pointer to RGB555 palette entries.
 * @param len Byte length of palette data.
 * @param slot16 16-color palette slot index (0..15), ignored when is256Color is true.
 * @param is256Color True for 256-color sprites, false for 16-color sprites.
 */
void uploadSpritePalette(Screen screen, const void* pal, uint32_t len, uint8_t slot16 = 0, bool is256Color = false);

/**
 * @brief Clears a 16-color sprite palette slot to black/transparent.
 * @param screen Target screen (MAIN or SUB).
 * @param slot16 16-color palette slot index (0..15).
 */
void clearSpritePaletteSlot(Screen screen, uint8_t slot16);

/**
 * @brief Sets an OAM affine transformation matrix slot (0..31).
 * @param screen Target screen (MAIN or SUB).
 * @param slot Affine matrix slot index.
 * @param angle NDS 15-bit angle.
 * @param sx Horizontal scale in 8.8 fixed point (256 = 1.0).
 * @param sy Vertical scale in 8.8 fixed point (256 = 1.0).
 */
void setSpriteAffine(Screen screen, uint8_t slot, int16_t angle, int sx, int sy);

/**
 * @brief Sets all OAM attributes for a sprite slot.
 * @param screen Target screen (MAIN or SUB).
 * @param oamIndex Sprite slot index (0..127).
 * @param desc Complete SpriteDrawDesc parameters.
 */
void setSprite(Screen screen, int oamIndex, const SpriteDrawDesc& desc);

/**
 * @brief Updates only the X/Y screen position of an active sprite slot.
 * @param screen Target screen (MAIN or SUB).
 * @param oamIndex Sprite slot index (0..127).
 * @param x New X coordinate.
 * @param y New Y coordinate.
 */
void setSpriteXY(Screen screen, int oamIndex, int16_t x, int16_t y);

/**
 * @brief Shows or hides a single OAM sprite slot.
 * @param screen Target screen (MAIN or SUB).
 * @param oamIndex Sprite slot index (0..127).
 * @param hidden True to hide, false to show.
 */
void setSpriteHidden(Screen screen, int oamIndex, bool hidden);

/**
 * @brief Enables or disables hardware alpha-blend attribute on an OAM sprite slot.
 * @param screen Target screen (MAIN or SUB).
 * @param oamIndex Sprite slot index (0..127).
 * @param blended True to enable blending, false to disable.
 */
void setSpriteBlended(Screen screen, int oamIndex, bool blended);

/**
 * @brief Disables a single OAM sprite slot (safe for both normal and affine sprites).
 * @param screen Target screen (MAIN or SUB).
 * @param oamIndex Sprite slot index (0..127).
 */
void clearSprite(Screen screen, int oamIndex);

/**
 * @brief Disables a contiguous range of OAM sprite slots.
 * @param screen Target screen (MAIN or SUB).
 * @param startIndex First sprite slot index.
 * @param count Number of slots to clear.
 */
void clearSprites(Screen screen, int startIndex, int count);

/**
 * @brief Helper converting pixel width/height into a SpriteDims enumerator.
 * @param w Width in pixels.
 * @param h Height in pixels.
 * @param fallbackSquare Square fallback dimension if w or h <= 0.
 * @return Matching SpriteDims value.
 */
constexpr SpriteDims resolveSpriteDims(int w, int h, int fallbackSquare = 32)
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

/**
 * @brief Converts an NDS SpriteSizeMode enum value (from FlatBuffers) to SpriteDims.
 * @param ndsSizeEnum Raw Nds::SpriteSizeMode / SpriteSize integer value.
 * @return Matching SpriteDims value.
 */
constexpr SpriteDims resolveSpriteDimsFromNdsSize(int ndsSizeEnum)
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

} // namespace aegis::hal
