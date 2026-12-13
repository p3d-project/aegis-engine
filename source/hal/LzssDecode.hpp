/**
 * @file    LzssDecode.hpp
 * @brief   Portable Nintendo LZ77 (0x10 header) software decoder for PC, Web, and host-test HAL backends.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstdint>

namespace aegis::hal::detail
{

/**
 * @brief Decodes a standard Nintendo 0x10 LZ77 stream into @p dst.
 * @return True on success, false on malformed header, truncated stream, or out-of-range back-reference.
 */
inline bool decodeLzss10(const void* src, uint32_t srcSize, void* dst, uint32_t dstSize)
{
    if (src == nullptr || dst == nullptr || srcSize < 4u || dstSize == 0u)
    {
        return false;
    }
    const auto* in = static_cast<const uint8_t*>(src);
    if (in[0] != 0x10u)
    {
        return false;
    }
    const uint32_t expectedSize =
        static_cast<uint32_t>(in[1]) | (static_cast<uint32_t>(in[2]) << 8) | (static_cast<uint32_t>(in[3]) << 16);
    if (expectedSize == 0u || expectedSize > dstSize)
    {
        return false;
    }

    auto* out = static_cast<uint8_t*>(dst);
    uint32_t inPos = 4u;
    uint32_t outPos = 0u;

    while (outPos < expectedSize)
    {
        if (inPos >= srcSize)
        {
            return false;
        }
        const uint8_t flags = in[inPos++];
        for (int bit = 7; bit >= 0 && outPos < expectedSize; --bit)
        {
            if ((flags & (1u << bit)) == 0u)
            {
                if (inPos >= srcSize)
                {
                    return false;
                }
                out[outPos++] = in[inPos++];
            }
            else
            {
                if (inPos + 1u >= srcSize)
                {
                    return false;
                }
                const uint8_t b1 = in[inPos++];
                const uint8_t b2 = in[inPos++];
                const uint32_t len = static_cast<uint32_t>((b1 >> 4) & 0x0Fu) + 3u;
                const uint32_t disp = ((static_cast<uint32_t>(b1 & 0x0Fu) << 8) | static_cast<uint32_t>(b2)) + 1u;
                if (disp == 0u || disp > outPos)
                {
                    return false;
                }
                for (uint32_t k = 0; k < len && outPos < expectedSize; ++k)
                {
                    out[outPos] = out[outPos - disp];
                    ++outPos;
                }
            }
        }
    }
    return true;
}

} // namespace aegis::hal::detail
