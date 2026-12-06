/**
 * @file    GraphicsTypes.hpp
 * @brief   Defines 2D graphic asset handles and sprite metadata types.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include <cstdint>
#include <string>

/**
 * @brief Holds loaded graphics data (tiles, palette, and optional tilemap).
 */
struct GraphicAsset
{
    int id = -1;
    void* tiles = nullptr;
    uint32_t tilesLen = 0;
    void* pal = nullptr;
    uint32_t palLen = 0;
    void* map = nullptr;
    uint32_t mapLen = 0;
};
