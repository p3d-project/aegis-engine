/**
 * @file    GraphicsTypes.hpp
 * @brief   Defines 2D graphic asset handles and sprite metadata types.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include <cstdint>

#include <nds.h>
#include <string>

/**
 * @brief Holds loaded graphics data
 */
struct GraphicAsset
{
    int id = -1;
    void* tiles = nullptr;
    uint32_t tilesLen = -1;
    void* pal = nullptr;
    uint32_t palLen = -1;
    void* map = nullptr;
    uint32_t mapLen = -1;
};

/**
 * @brief A simple sprite structure
 */
struct Sprite
{
    SpriteSize size{};
    SpriteColorFormat format{};
    int paletteAlpha = 0;
    uint16_t* gfx = nullptr;
};

/**
 * @brief Data to render a Sprite
 */
struct SpriteRenderState
{
    // sprite data
    Sprite& sprite;

    // render data
    int x = 0;
    int y = 0;
    int priority = 1;
    int affineIndex = 0;
    bool hflip = false;
    bool vflip = false;
    // uncommon
    bool hide = false;
    bool sizeDouble = false;
    bool mosaic = false;
};

/**
 * @brief Data to perform a transformation on a Sprite
 */
struct SpriteTransform
{
    int angle = 0;
    int sx = 0;
    int sy = 0;
};

/**
 * @brief Data to manage the lifecycle of a sprite
 */
struct SpritePayload
{
    SpriteRenderState& srs;
    // SpriteTransform spriteTransform; // TODO: remove? This is an operation *on* a sprite, not dealing with lifecyle of a sprite

    const std::string& spritePath;
    GraphicAsset& ga;

    int spriteType = 0;
    int spriteVariant = 0;
};
