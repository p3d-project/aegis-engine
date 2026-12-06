/**
 * @file    SaveTypes.hpp
 * @brief   Defines save file version and header structures.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstdint>

struct GameVersion
{
    uint8_t majorVersion;
    uint8_t minorVersion;
    uint8_t patchVersion;
    bool operator==(const GameVersion& other) const = default;
} __attribute__((packed));

struct SaveHeader
{
    GameVersion version;
    // add save checksum
} __attribute__((packed));
