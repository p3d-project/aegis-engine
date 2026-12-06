/**
 * @file    MovementTypes.hpp
 * @brief   Defines player tile types, position, stair, and movement config structs.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "core/geometry.hpp"
#include "types/ndsTypes.hpp"
#include "types/types.hpp"
#include <nds.h>

enum class TileType
{
    NO_COLLISION = 0,
    COLLISION = 1,
    SAVE = 2,
    INTERACT = 3,

    // scenes / events
    SCENE_0 = 400,
    SCENE_1 = 401,
    SCENE_2 = 402,
    SCENE_3 = 403,
    SCENE_4 = 404,
    SCENE_5 = 405,
    SCENE_6 = 406,
    SCENE_7 = 407,
    SCENE_8 = 408,
    SCENE_9 = 409,
};

struct CharacterPosition
{
    ae::q20_12_t x;
    ae::q20_12_t z;
    ae::q20_12_t y; // height
    ae::q20_12_t facingAngle;
};

struct StairSegment
{
    ae::q20_12_t x0, z0;
    ae::q20_12_t x1, z1;
    ae::q20_12_t halfWidth;
    ae::q20_12_t y0, y1;
};

struct HeightRegion
{
    ae::q20_12_t minX, maxX;
    ae::q20_12_t minZ, maxZ;
    ae::q20_12_t height;
};
/**
 * @brief A struct that holds initial config values for the MovementComponent
 */
struct MovementConfig
{
    //stair traversal
    ae::q20_12_t baseHeight{0};

    const StairSegment* stairs = nullptr;
    int stairCount = 0;

    const HeightRegion* landings = nullptr;
    int landingCount = 0;

    // 3D environment
    int mapWidth;
    int mapHeight;
    const uint16_t* collisionMap;

    // world
    ae::q20_12_t tileSize;
    ae::q20_12_t worldOffsetX;
    ae::q20_12_t worldOffsetZ;
    Point2D<ae::q20_12_t> characterSize;

    // translation
    ae::q20_12_t speed;
    ae::q20_12_t height;
    Point2D<ae::q20_12_t> characterTranslate;
    ae::q20_12_t characterFacingAngle;

    MovementConfig() = default;

    MovementConfig(int iMapWidth,
                   int iMapHeight,
                   const uint16_t* iCollisionMap,
                   ae::q20_12_t iTileSize,
                   ae::q20_12_t iWorldOffsetX,
                   ae::q20_12_t iWorldOffsetZ,
                   Point2D<ae::q20_12_t> iCharacterSize,
                   ae::q20_12_t iSpeed,
                   ae::q20_12_t iHeight,
                   Point2D<ae::q20_12_t> iCharacterTranslate,
                   ae::q20_12_t iCharacterFacingAngle)
        : baseHeight(iHeight), mapWidth(iMapWidth), mapHeight(iMapHeight), collisionMap(iCollisionMap),
          tileSize(iTileSize), worldOffsetX(iWorldOffsetX), worldOffsetZ(iWorldOffsetZ), characterSize(iCharacterSize),
          speed(iSpeed), height(iHeight), characterTranslate(iCharacterTranslate),
          characterFacingAngle(iCharacterFacingAngle)
    {
    }
};
