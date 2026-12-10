/**
 * @file    SaveTypes.hpp
 * @brief   Defines save file version and header structures.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstdint>

#pragma pack(push, 1)
struct GameVersion
{
    uint8_t majorVersion;
    uint8_t minorVersion;
    uint8_t patchVersion;
    bool operator==(const GameVersion& other) const = default;
};

struct SaveHeader
{
    GameVersion version;
    // add save checksum
};
#pragma pack(pop)
