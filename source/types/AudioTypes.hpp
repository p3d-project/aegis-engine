/**
 * @file    AudioTypes.hpp
 * @brief   Defines QOA audio player and sound effect data types.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include <cstdint>
#include <cstdio>
#include <p3d-qoa>

/**
 * @brief QOA audio stream data
 */
struct qoaplay_desc
{
    qoa_desc info;
    FILE* file;
    uint32_t firstFramePos;
    uint32_t samplePos;

    uint32_t bufferLen;
    uint8_t* buffer;

    uint32_t sampleDataPos;
    uint32_t sampleDataLen;
    short* sampleData;
};

/**
 * @brief Generic sound effect identifier (maps to game-defined Maxmod soundbank IDs)
 */
using SFXId = int;
