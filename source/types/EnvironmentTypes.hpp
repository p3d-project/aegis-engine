/**
 * @file    EnvironmentTypes.hpp
 * @brief   Defines 3D environment billboard data types.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "types/NdsTypes.hpp"
#include "types/Types.hpp"

struct BillboardData
{
    const char* name;
    ae::q4_12_t x, y, z;
    ae::q4_12_t halfWidth;
    ae::q4_12_t halfHeight;

    int texSlot;

    ae::q12_4_t u0, v0;
    ae::q12_4_t u1, v1;
};
