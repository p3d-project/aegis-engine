/**
 * @file    GxDecoderSdl3.hpp
 * @brief   Decodes pre-baked Nintendo DS GX FIFO display lists into triangle vertex arrays for OpenGL 3.3 / WebGL 2.0.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstdint>
#include <vector>

namespace aegis::hal::sdl3
{

/**
 * @brief Decoded 3D vertex ready for OpenGL VBO upload (UVs stored in texel units, divided by texture size in shader).
 */
struct GxVertex
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
};

namespace detail
{
inline int paramCountForGxCmd(uint8_t cmd)
{
    switch (cmd)
    {
    case 0x00: // NOP
    case 0x11: // MTX_PUSH
    case 0x15: // MTX_IDENTITY
    case 0x41: // END
        return 0;
    case 0x10: // MTX_MODE
    case 0x12: // MTX_POP
    case 0x13: // MTX_STORE
    case 0x14: // MTX_RESTORE
    case 0x20: // COLOR
    case 0x21: // NORMAL
    case 0x22: // TEXCOORD
    case 0x24: // VTX_10
    case 0x25: // VTX_XY
    case 0x26: // VTX_XZ
    case 0x27: // VTX_YZ
    case 0x28: // VTX_DIFF
    case 0x29: // POLYGON_ATTR
    case 0x2A: // TEXIMAGE_PARAM
    case 0x2B: // PLTT_BASE
    case 0x30: // DIF_AMB
    case 0x31: // SPE_EMI
    case 0x32: // LIGHT_VECTOR
    case 0x33: // LIGHT_COLOR
    case 0x40: // BEGIN
    case 0x50: // SWAP_BUFFERS
    case 0x60: // VIEWPORT
    case 0x72: // VEC_TEST
        return 1;
    case 0x23: // VTX_16
    case 0x71: // POS_TEST
        return 2;
    case 0x1B: // MTX_SCALE
    case 0x1C: // MTX_TRANS
    case 0x70: // BOX_TEST
        return 3;
    case 0x17: // MTX_LOAD_4x3
    case 0x19: // MTX_MULT_4x3
        return 12;
    case 0x16: // MTX_LOAD_4x4
    case 0x18: // MTX_MULT_4x4
        return 16;
    case 0x1A: // MTX_MULT_3x3
        return 9;
    case 0x34: // SHININESS
        return 32;
    default:
        return 0;
    }
}

inline int16_t signExtend10(uint32_t v)
{
    v &= 0x3FFu;
    if ((v & 0x200u) != 0)
    {
        v |= 0xFC00u;
    }
    return static_cast<int16_t>(v);
}

inline void flushPrimitive(uint32_t primType, const std::vector<GxVertex>& primVerts, std::vector<GxVertex>& outTris)
{
    const size_t n = primVerts.size();
    if (primType == 0) // GL_TRIANGLES
    {
        const size_t triVerts = (n / 3u) * 3u;
        for (size_t i = 0; i < triVerts; ++i)
        {
            outTris.push_back(primVerts[i]);
        }
    }
    else if (primType == 1) // GL_QUADS
    {
        for (size_t i = 0; i + 3u < n; i += 4u)
        {
            outTris.push_back(primVerts[i + 0]);
            outTris.push_back(primVerts[i + 1]);
            outTris.push_back(primVerts[i + 2]);
            outTris.push_back(primVerts[i + 0]);
            outTris.push_back(primVerts[i + 2]);
            outTris.push_back(primVerts[i + 3]);
        }
    }
    else if (primType == 2) // GL_TRIANGLE_STRIP
    {
        for (size_t i = 2; i < n; ++i)
        {
            if ((i & 1u) == 0)
            {
                outTris.push_back(primVerts[i - 2]);
                outTris.push_back(primVerts[i - 1]);
                outTris.push_back(primVerts[i]);
            }
            else
            {
                outTris.push_back(primVerts[i - 1]);
                outTris.push_back(primVerts[i - 2]);
                outTris.push_back(primVerts[i]);
            }
        }
    }
    else if (primType == 3) // GL_QUAD_STRIP
    {
        for (size_t i = 0; i + 3u < n; i += 2u)
        {
            outTris.push_back(primVerts[i + 0]);
            outTris.push_back(primVerts[i + 1]);
            outTris.push_back(primVerts[i + 3]);
            outTris.push_back(primVerts[i + 0]);
            outTris.push_back(primVerts[i + 3]);
            outTris.push_back(primVerts[i + 2]);
        }
    }
}
} // namespace detail

/**
 * @brief Decodes a glCallList-formatted GX command stream (word[0] = count) into a flat triangle list.
 * @param gxCommands Pointer to uint32_t GX display list.
 * @return Vector of decoded GxVertex triples (length is always a multiple of 3).
 */
inline std::vector<GxVertex> decodeGxDisplayList(const uint32_t* gxCommands)
{
    std::vector<GxVertex> outTris;
    if (gxCommands == nullptr)
    {
        return outTris;
    }

    const uint32_t wordCount = gxCommands[0];
    const uint32_t* words = gxCommands + 1;

    GxVertex cur{};
    bool inPrimitive = false;
    uint32_t primType = 0;
    std::vector<GxVertex> primVerts;

    uint32_t idx = 0;
    while (idx < wordCount)
    {
        const uint32_t packed = words[idx++];
        for (int slot = 0; slot < 4; ++slot)
        {
            const uint8_t cmd = static_cast<uint8_t>((packed >> (slot * 8)) & 0xFFu);
            if (cmd == 0x00)
            {
                continue;
            }
            const int pCount = detail::paramCountForGxCmd(cmd);
            if (idx + static_cast<uint32_t>(pCount) > wordCount)
            {
                idx = wordCount;
                break;
            }

            switch (cmd)
            {
            case 0x20: // COLOR (RGB555)
            {
                const uint32_t p = words[idx];
                cur.r = static_cast<float>(p & 0x1Fu) / 31.0f;
                cur.g = static_cast<float>((p >> 5) & 0x1Fu) / 31.0f;
                cur.b = static_cast<float>((p >> 10) & 0x1Fu) / 31.0f;
                break;
            }
            case 0x22: // TEXCOORD (two signed Q12.4 texel values)
            {
                const uint32_t p = words[idx];
                const int16_t u16 = static_cast<int16_t>(p & 0xFFFFu);
                const int16_t v16 = static_cast<int16_t>((p >> 16) & 0xFFFFu);
                cur.u = static_cast<float>(u16) / 16.0f;
                cur.v = static_cast<float>(v16) / 16.0f;
                break;
            }
            case 0x23: // VTX_16 (three signed Q4.12 coordinates)
            {
                const uint32_t p0 = words[idx];
                const uint32_t p1 = words[idx + 1];
                cur.x = static_cast<float>(static_cast<int16_t>(p0 & 0xFFFFu)) / 4096.0f;
                cur.y = static_cast<float>(static_cast<int16_t>((p0 >> 16) & 0xFFFFu)) / 4096.0f;
                cur.z = static_cast<float>(static_cast<int16_t>(p1 & 0xFFFFu)) / 4096.0f;
                if (inPrimitive)
                {
                    primVerts.push_back(cur);
                }
                break;
            }
            case 0x24: // VTX_10 (three signed 10-bit Q4.6 coordinates)
            {
                const uint32_t p = words[idx];
                cur.x = static_cast<float>(detail::signExtend10(p)) / 64.0f;
                cur.y = static_cast<float>(detail::signExtend10(p >> 10)) / 64.0f;
                cur.z = static_cast<float>(detail::signExtend10(p >> 20)) / 64.0f;
                if (inPrimitive)
                {
                    primVerts.push_back(cur);
                }
                break;
            }
            case 0x25: // VTX_XY
            {
                const uint32_t p = words[idx];
                cur.x = static_cast<float>(static_cast<int16_t>(p & 0xFFFFu)) / 4096.0f;
                cur.y = static_cast<float>(static_cast<int16_t>((p >> 16) & 0xFFFFu)) / 4096.0f;
                if (inPrimitive)
                {
                    primVerts.push_back(cur);
                }
                break;
            }
            case 0x26: // VTX_XZ
            {
                const uint32_t p = words[idx];
                cur.x = static_cast<float>(static_cast<int16_t>(p & 0xFFFFu)) / 4096.0f;
                cur.z = static_cast<float>(static_cast<int16_t>((p >> 16) & 0xFFFFu)) / 4096.0f;
                if (inPrimitive)
                {
                    primVerts.push_back(cur);
                }
                break;
            }
            case 0x27: // VTX_YZ
            {
                const uint32_t p = words[idx];
                cur.y = static_cast<float>(static_cast<int16_t>(p & 0xFFFFu)) / 4096.0f;
                cur.z = static_cast<float>(static_cast<int16_t>((p >> 16) & 0xFFFFu)) / 4096.0f;
                if (inPrimitive)
                {
                    primVerts.push_back(cur);
                }
                break;
            }
            case 0x28: // VTX_DIFF
            {
                const uint32_t p = words[idx];
                cur.x += static_cast<float>(detail::signExtend10(p)) / 4096.0f;
                cur.y += static_cast<float>(detail::signExtend10(p >> 10)) / 4096.0f;
                cur.z += static_cast<float>(detail::signExtend10(p >> 20)) / 4096.0f;
                if (inPrimitive)
                {
                    primVerts.push_back(cur);
                }
                break;
            }
            case 0x40: // BEGIN
            {
                if (inPrimitive && !primVerts.empty())
                {
                    detail::flushPrimitive(primType, primVerts, outTris);
                    primVerts.clear();
                }
                primType = words[idx] & 3u;
                inPrimitive = true;
                break;
            }
            case 0x41: // END
            {
                if (inPrimitive && !primVerts.empty())
                {
                    detail::flushPrimitive(primType, primVerts, outTris);
                    primVerts.clear();
                }
                inPrimitive = false;
                break;
            }
            default:
                break;
            }
            idx += static_cast<uint32_t>(pCount);
        }
    }

    if (inPrimitive && !primVerts.empty())
    {
        detail::flushPrimitive(primType, primVerts, outTris);
    }
    return outTris;
}

} // namespace aegis::hal::sdl3
