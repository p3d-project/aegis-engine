#include "Scene.hpp"
#include "hal/Display2D.hpp"
#include "hal/Input.hpp"
#include "hal/Renderer3D.hpp"
#include "hal/System.hpp"
#include "hal/Thread.hpp"
#include "platform/sdl3/GxDecoderSdl3.hpp"
#include "resources/GraphicLoader.hpp"
#include "systems/AudioSystem.hpp"
#include "ui/UI.hpp"
#include "utils/IOUtils.hpp"
#include "utils/MathUtils.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <entt/entt.hpp>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <numbers>
#include <string>
#include <vector>

namespace
{
uint32_t packGxCmds(uint8_t c0, uint8_t c1 = 0, uint8_t c2 = 0, uint8_t c3 = 0)
{
    return static_cast<uint32_t>(c0) | (static_cast<uint32_t>(c1) << 8) | (static_cast<uint32_t>(c2) << 16) |
           (static_cast<uint32_t>(c3) << 24);
}

uint32_t packVtx16XY(int16_t x, int16_t y)
{
    return static_cast<uint32_t>(static_cast<uint16_t>(x)) | (static_cast<uint32_t>(static_cast<uint16_t>(y)) << 16);
}

uint32_t packSigned10x3(int16_t x, int16_t y, int16_t z)
{
    const uint32_t ux = static_cast<uint32_t>(x) & 0x3FFu;
    const uint32_t uy = static_cast<uint32_t>(y) & 0x3FFu;
    const uint32_t uz = static_cast<uint32_t>(z) & 0x3FFu;
    return ux | (uy << 10) | (uz << 20);
}

struct ScopedTempDir
{
    std::filesystem::path path;

    explicit ScopedTempDir(const char* prefix)
    {
        static std::atomic<uint64_t> counter{0};
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
        path = std::filesystem::temp_directory_path() /
               (std::string("aegis_") + prefix + "_" + std::to_string(stamp) + "_" + std::to_string(seq));
        std::filesystem::create_directories(path);
    }

    ~ScopedTempDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }

    ScopedTempDir(const ScopedTempDir&) = delete;
    ScopedTempDir& operator=(const ScopedTempDir&) = delete;
};

struct ScopedBasePathGuard
{
    std::string previous;

    explicit ScopedBasePathGuard(const std::string& tempBasePath) : previous(aegis::io::getBasePath())
    {
        aegis::io::setBasePath(tempBasePath);
    }

    ~ScopedBasePathGuard()
    {
        aegis::io::setBasePath(previous);
    }

    ScopedBasePathGuard(const ScopedBasePathGuard&) = delete;
    ScopedBasePathGuard& operator=(const ScopedBasePathGuard&) = delete;
};
} // namespace

TEST(HalAndIoTest, ResolveSpriteDimsCoversStandardAndFallbackSizes)
{
    using aegis::hal::resolveSpriteDims;
    using aegis::hal::resolveSpriteDimsFromNdsSize;
    using aegis::hal::SpriteDims;

    EXPECT_EQ(resolveSpriteDims(8, 8), SpriteDims::S_8X8);
    EXPECT_EQ(resolveSpriteDims(16, 8), SpriteDims::S_16X8);
    EXPECT_EQ(resolveSpriteDims(8, 16), SpriteDims::S_8X16);
    EXPECT_EQ(resolveSpriteDims(16, 16), SpriteDims::S_16X16);
    EXPECT_EQ(resolveSpriteDims(32, 16), SpriteDims::S_32X16);
    EXPECT_EQ(resolveSpriteDims(16, 32), SpriteDims::S_16X32);
    EXPECT_EQ(resolveSpriteDims(32, 32), SpriteDims::S_32X32);
    EXPECT_EQ(resolveSpriteDims(64, 32), SpriteDims::S_64X32);
    EXPECT_EQ(resolveSpriteDims(32, 64), SpriteDims::S_32X64);
    EXPECT_EQ(resolveSpriteDims(64, 64), SpriteDims::S_64X64);
    EXPECT_EQ(resolveSpriteDims(0, 0, 16), SpriteDims::S_16X16);
    EXPECT_EQ(resolveSpriteDims(13, 17), SpriteDims::S_32X32);

    EXPECT_EQ(resolveSpriteDimsFromNdsSize(static_cast<int>(Nds::SpriteSizeMode_Size_8x8)), SpriteDims::S_8X8);
    EXPECT_EQ(resolveSpriteDimsFromNdsSize(static_cast<int>(Nds::SpriteSizeMode_Size_16x16)), SpriteDims::S_16X16);
    EXPECT_EQ(resolveSpriteDimsFromNdsSize(static_cast<int>(Nds::SpriteSizeMode_Size_32x32)), SpriteDims::S_32X32);
    EXPECT_EQ(resolveSpriteDimsFromNdsSize(static_cast<int>(Nds::SpriteSizeMode_Size_64x64)), SpriteDims::S_64X64);
    EXPECT_EQ(resolveSpriteDimsFromNdsSize(999), SpriteDims::S_32X32);
}

TEST(HalAndIoTest, SyntheticInputUpdatesKeysAndTouchOnNullHal)
{
    using aegis::hal::Key;
    using namespace aegis::hal;
    const uint32_t down = keyBit(Key::A) | keyBit(Key::START);
    const uint32_t held = keyBit(Key::RIGHT);
    const TouchPoint tp{120, 80, true};

    setSyntheticInput(down, held, tp);
    EXPECT_EQ(keysDown(), down);
    EXPECT_EQ(keysHeld(), held);
    const TouchPoint read = readTouch();
    EXPECT_EQ(read.px, 120);
    EXPECT_EQ(read.py, 80);
    EXPECT_TRUE(read.active);

    setSyntheticInput(0, 0, {});
    EXPECT_EQ(keysDown(), 0u);
    EXPECT_EQ(keysHeld(), 0u);
    EXPECT_FALSE(readTouch().active);
}

TEST(HalAndIoTest, IOUtilsLoadToRamAndOpenFileRespectBasePath)
{
    ScopedTempDir tmpDir("io_test");
    const std::filesystem::path filePath = tmpDir.path / "sample.bin";
    const char payload[] = "AEGIS_IO_OK";
    {
        FILE* f = std::fopen(filePath.string().c_str(), "wb");
        ASSERT_NE(f, nullptr);
        const size_t written = std::fwrite(payload, 1, sizeof(payload) - 1, f);
        std::fclose(f);
        ASSERT_EQ(written, sizeof(payload) - 1);
    }

    ScopedBasePathGuard baseGuard(tmpDir.path.generic_string() + "/");

    uint32_t loadedSize = 0;
    void* ram = aegis::io::loadToRAM("sample.bin", &loadedSize);
    ASSERT_NE(ram, nullptr);
    EXPECT_EQ(loadedSize, sizeof(payload) - 1);
    if (loadedSize == sizeof(payload) - 1)
    {
        EXPECT_EQ(std::memcmp(ram, payload, loadedSize), 0);
    }
    aegis::io::unloadFromRAM(ram);

    void* raw = aegis::io::openFile("sample.bin");
    ASSERT_NE(raw, nullptr);
    EXPECT_EQ(std::memcmp(raw, payload, sizeof(payload) - 1), 0);
    aegis::io::unloadFromRAM(raw);

    const auto fb = aegis::io::openFileBuffer("sample.bin");
    EXPECT_NE(fb.get(), nullptr);
    EXPECT_EQ(fb.length(), sizeof(payload) - 1);

    EXPECT_EQ(aegis::io::loadToRAM("does_not_exist.bin", &loadedSize), nullptr);
    EXPECT_EQ(loadedSize, 0u);
}

TEST(HalAndIoTest, GxDecoderDecodesTrianglesAndQuadsWithColorAndUv)
{
    using aegis::hal::sdl3::decodeGxDisplayList;

    // Null / empty stream safety
    EXPECT_TRUE(decodeGxDisplayList(nullptr).empty());
    const uint32_t emptyList[1] = {0};
    EXPECT_TRUE(decodeGxDisplayList(emptyList).empty());

    // Build a display list: BEGIN(GL_QUADS=1), COLOR(red=31), TEXCOORD(16, 32), 4x VTX_16, END
    std::vector<uint32_t> dl;
    dl.push_back(0); // word count placeholder
    // Group 1: BEGIN (0x40), COLOR (0x20), TEXCOORD (0x22), VTX_16 (0x23)
    dl.push_back(packGxCmds(0x40, 0x20, 0x22, 0x23));
    dl.push_back(1u);                              // GL_QUADS
    dl.push_back(31u);                             // RGB555 pure red (r=31, g=0, b=0)
    dl.push_back((16u << 4) | ((32u << 4) << 16)); // s=16.0, t=32.0 (12.4 fixed)
    dl.push_back(packVtx16XY(0, 0));               // v0 (0, 0, 0)
    dl.push_back(0u);
    // Group 2: 3 more VTX_16 + END (0x41)
    dl.push_back(packGxCmds(0x23, 0x23, 0x23, 0x41));
    dl.push_back(packVtx16XY(4096, 0)); // v1 (1, 0, 0)
    dl.push_back(0u);
    dl.push_back(packVtx16XY(4096, 4096)); // v2 (1, 1, 0)
    dl.push_back(0u);
    dl.push_back(packVtx16XY(0, 4096)); // v3 (0, 1, 0)
    dl.push_back(0u);
    dl[0] = static_cast<uint32_t>(dl.size() - 1);

    const auto verts = decodeGxDisplayList(dl.data());
    ASSERT_EQ(verts.size(), 6u); // 1 quad -> 2 triangles = 6 vertices
    EXPECT_NEAR(verts[0].r, 1.0f, 1e-4f);
    EXPECT_NEAR(verts[0].g, 0.0f, 1e-4f);
    EXPECT_NEAR(verts[0].u, 16.0f, 1e-4f);
    EXPECT_NEAR(verts[0].v, 32.0f, 1e-4f);
    EXPECT_NEAR(verts[2].x, 1.0f, 1e-4f);
    EXPECT_NEAR(verts[2].y, 1.0f, 1e-4f);
}

TEST(HalAndIoTest, GxDecoderDecodesTrianglesTriangleStripAndQuadStrip)
{
    using aegis::hal::sdl3::decodeGxDisplayList;

    // 1) GL_TRIANGLES (primType = 0): 4 verts -> 1 complete triangle (3 verts), trailing vertex ignored
    {
        std::vector<uint32_t> dl;
        dl.push_back(0);
        dl.push_back(packGxCmds(0x40, 0x23, 0x23, 0x23));
        dl.push_back(0u); // GL_TRIANGLES
        dl.push_back(packVtx16XY(0, 0));
        dl.push_back(0u);
        dl.push_back(packVtx16XY(4096, 0));
        dl.push_back(0u);
        dl.push_back(packVtx16XY(0, 4096));
        dl.push_back(0u);
        dl.push_back(packGxCmds(0x23, 0x41)); // trailing incomplete vertex + END
        dl.push_back(packVtx16XY(8192, 8192));
        dl.push_back(0u);
        dl[0] = static_cast<uint32_t>(dl.size() - 1);

        const auto verts = decodeGxDisplayList(dl.data());
        ASSERT_EQ(verts.size(), 3u);
        EXPECT_NEAR(verts[0].x, 0.0f, 1e-4f);
        EXPECT_NEAR(verts[1].x, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[2].y, 1.0f, 1e-4f);
    }

    // 2) GL_TRIANGLE_STRIP (primType = 2): 4 verts -> 2 triangles with alternating winding
    //    tri0 (i=2, even): (v0, v1, v2), tri1 (i=3, odd): (v2, v1, v3)
    {
        std::vector<uint32_t> dl;
        dl.push_back(0);
        dl.push_back(packGxCmds(0x40, 0x23, 0x23, 0x23));
        dl.push_back(2u); // GL_TRIANGLE_STRIP
        dl.push_back(packVtx16XY(0, 0));
        dl.push_back(0u); // v0 (0, 0)
        dl.push_back(packVtx16XY(4096, 0));
        dl.push_back(0u); // v1 (1, 0)
        dl.push_back(packVtx16XY(0, 4096));
        dl.push_back(0u); // v2 (0, 1)
        dl.push_back(packGxCmds(0x23, 0x41));
        dl.push_back(packVtx16XY(4096, 4096));
        dl.push_back(0u); // v3 (1, 1)
        dl[0] = static_cast<uint32_t>(dl.size() - 1);

        const auto verts = decodeGxDisplayList(dl.data());
        ASSERT_EQ(verts.size(), 6u);
        // Triangle 0: v0(0,0), v1(1,0), v2(0,1)
        EXPECT_NEAR(verts[0].x, 0.0f, 1e-4f);
        EXPECT_NEAR(verts[0].y, 0.0f, 1e-4f);
        EXPECT_NEAR(verts[1].x, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[1].y, 0.0f, 1e-4f);
        EXPECT_NEAR(verts[2].x, 0.0f, 1e-4f);
        EXPECT_NEAR(verts[2].y, 1.0f, 1e-4f);
        // Triangle 1 (odd index, swapped winding): v2(0,1), v1(1,0), v3(1,1)
        EXPECT_NEAR(verts[3].x, 0.0f, 1e-4f);
        EXPECT_NEAR(verts[3].y, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[4].x, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[4].y, 0.0f, 1e-4f);
        EXPECT_NEAR(verts[5].x, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[5].y, 1.0f, 1e-4f);
    }

    // 3) GL_QUAD_STRIP (primType = 3): 6 verts -> 2 quads = 12 triangle verts
    {
        std::vector<uint32_t> dl;
        dl.push_back(0);
        dl.push_back(packGxCmds(0x40, 0x23, 0x23, 0x23));
        dl.push_back(3u); // GL_QUAD_STRIP
        dl.push_back(packVtx16XY(0, 0));
        dl.push_back(0u); // v0 (0,0)
        dl.push_back(packVtx16XY(0, 4096));
        dl.push_back(0u); // v1 (0,1)
        dl.push_back(packVtx16XY(4096, 0));
        dl.push_back(0u); // v2 (1,0)
        dl.push_back(packGxCmds(0x23, 0x23, 0x23, 0x41));
        dl.push_back(packVtx16XY(4096, 4096));
        dl.push_back(0u); // v3 (1,1)
        dl.push_back(packVtx16XY(8192, 0));
        dl.push_back(0u); // v4 (2,0)
        dl.push_back(packVtx16XY(8192, 4096));
        dl.push_back(0u); // v5 (2,1)
        dl[0] = static_cast<uint32_t>(dl.size() - 1);

        const auto verts = decodeGxDisplayList(dl.data());
        ASSERT_EQ(verts.size(), 12u);
        // Quad 0: (v0, v1, v3), (v0, v3, v2)
        EXPECT_NEAR(verts[0].x, 0.0f, 1e-4f);
        EXPECT_NEAR(verts[1].y, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[2].x, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[2].y, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[5].x, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[5].y, 0.0f, 1e-4f);
        // Quad 1: (v2, v3, v5), (v2, v5, v4)
        EXPECT_NEAR(verts[6].x, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[8].x, 2.0f, 1e-4f);
        EXPECT_NEAR(verts[8].y, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[11].x, 2.0f, 1e-4f);
        EXPECT_NEAR(verts[11].y, 0.0f, 1e-4f);
    }
}

TEST(HalAndIoTest, GxDecoderDecodesCompactVerticesAndSkipsMultiWordCommands)
{
    using aegis::hal::sdl3::decodeGxDisplayList;

    // VTX_10 (0x24) negative signExtend10 values + MTX_MULT_4x4 (0x18, 16 words) skip
    {
        std::vector<uint32_t> dl;
        dl.push_back(0);
        dl.push_back(packGxCmds(0x40, 0x18, 0x24, 0x24));
        dl.push_back(0u); // GL_TRIANGLES
        for (int i = 0; i < 16; ++i)
        {
            dl.push_back(0xDEADBEEFu); // 16-word MTX_MULT_4x4 payload to skip
        }
        dl.push_back(packSigned10x3(-64, -128, 64));  // (-1.0, -2.0, +1.0)
        dl.push_back(packSigned10x3(-512, 0, -64));   // (-8.0,  0.0, -1.0)
        dl.push_back(packGxCmds(0x24, 0x41));         // 3rd vertex + END
        dl.push_back(packSigned10x3(128, -256, 256)); // (+2.0, -4.0, +4.0)
        dl[0] = static_cast<uint32_t>(dl.size() - 1);

        const auto verts = decodeGxDisplayList(dl.data());
        ASSERT_EQ(verts.size(), 3u);
        EXPECT_NEAR(verts[0].x, -1.0f, 1e-4f);
        EXPECT_NEAR(verts[0].y, -2.0f, 1e-4f);
        EXPECT_NEAR(verts[0].z, 1.0f, 1e-4f);
        EXPECT_NEAR(verts[1].x, -8.0f, 1e-4f);
        EXPECT_NEAR(verts[1].y, 0.0f, 1e-4f);
        EXPECT_NEAR(verts[1].z, -1.0f, 1e-4f);
        EXPECT_NEAR(verts[2].x, 2.0f, 1e-4f);
        EXPECT_NEAR(verts[2].y, -4.0f, 1e-4f);
        EXPECT_NEAR(verts[2].z, 4.0f, 1e-4f);
    }

    // VTX_XY (0x25), VTX_XZ (0x26), VTX_YZ (0x27) axis retention & VTX_DIFF (0x28) accumulation
    {
        std::vector<uint32_t> dl;
        dl.push_back(0);
        // 6 vertices in GL_TRIANGLES (2 triangles):
        // v0 = VTX_16(1, 2, 3)
        // v1 = VTX_XY(4, 5)   -> (4, 5, 3)
        // v2 = VTX_XZ(6, 7)   -> (6, 5, 7)
        // v3 = VTX_YZ(3, -1)  -> (6, 3, -1)
        // v4 = VTX_DIFF(+256, -128, +64) -> (6 + 0.0625, 3 - 0.03125, -1 + 0.015625)
        // v5 = VTX_DIFF(+256, -128, +64) -> (6 + 0.125,  3 - 0.0625,  -1 + 0.03125)
        dl.push_back(packGxCmds(0x40, 0x23, 0x25, 0x26));
        dl.push_back(0u); // GL_TRIANGLES
        dl.push_back(packVtx16XY(4096, 8192));
        dl.push_back(12288u);                    // z = 3.0
        dl.push_back(packVtx16XY(16384, 20480)); // x = 4.0, y = 5.0 (keep z = 3.0)
        dl.push_back(packVtx16XY(24576, 28672)); // x = 6.0, z = 7.0 (keep y = 5.0)
        dl.push_back(packGxCmds(0x27, 0x28, 0x28, 0x41));
        dl.push_back(packVtx16XY(12288, -4096));     // y = 3.0, z = -1.0 (keep x = 6.0)
        dl.push_back(packSigned10x3(256, -128, 64)); // delta 1
        dl.push_back(packSigned10x3(256, -128, 64)); // delta 2
        dl[0] = static_cast<uint32_t>(dl.size() - 1);

        const auto verts = decodeGxDisplayList(dl.data());
        ASSERT_EQ(verts.size(), 6u);
        // v1 (VTX_XY retains Z)
        EXPECT_NEAR(verts[1].x, 4.0f, 1e-4f);
        EXPECT_NEAR(verts[1].y, 5.0f, 1e-4f);
        EXPECT_NEAR(verts[1].z, 3.0f, 1e-4f);
        // v2 (VTX_XZ retains Y)
        EXPECT_NEAR(verts[2].x, 6.0f, 1e-4f);
        EXPECT_NEAR(verts[2].y, 5.0f, 1e-4f);
        EXPECT_NEAR(verts[2].z, 7.0f, 1e-4f);
        // v3 (VTX_YZ retains X)
        EXPECT_NEAR(verts[3].x, 6.0f, 1e-4f);
        EXPECT_NEAR(verts[3].y, 3.0f, 1e-4f);
        EXPECT_NEAR(verts[3].z, -1.0f, 1e-4f);
        // v4 (first VTX_DIFF)
        EXPECT_NEAR(verts[4].x, 6.0625f, 1e-5f);
        EXPECT_NEAR(verts[4].y, 2.96875f, 1e-5f);
        EXPECT_NEAR(verts[4].z, -0.984375f, 1e-5f);
        // v5 (second cumulative VTX_DIFF)
        EXPECT_NEAR(verts[5].x, 6.125f, 1e-5f);
        EXPECT_NEAR(verts[5].y, 2.9375f, 1e-5f);
        EXPECT_NEAR(verts[5].z, -0.96875f, 1e-5f);
    }
}

TEST(HalAndIoTest, GxDecoderHandlesTruncatedStreamsSafely)
{
    using aegis::hal::sdl3::decodeGxDisplayList;

    // Truncated MTX_MULT_4x4 (only 4 parameter words instead of 16)
    {
        const uint32_t dl[] = {5u, packGxCmds(0x18), 1u, 2u, 3u, 4u};
        EXPECT_TRUE(decodeGxDisplayList(dl).empty());
    }

    // Complete triangle followed by a truncated VTX_16 (1 param word instead of 2)
    {
        std::vector<uint32_t> dl;
        dl.push_back(0);
        dl.push_back(packGxCmds(0x40, 0x23, 0x23, 0x23));
        dl.push_back(0u); // GL_TRIANGLES
        dl.push_back(packVtx16XY(0, 0));
        dl.push_back(0u);
        dl.push_back(packVtx16XY(4096, 0));
        dl.push_back(0u);
        dl.push_back(packVtx16XY(0, 4096));
        dl.push_back(0u);
        dl.push_back(packGxCmds(0x23)); // needs 2 param words, only 1 follows
        dl.push_back(packVtx16XY(4096, 4096));
        dl[0] = static_cast<uint32_t>(dl.size() - 1);

        const auto verts = decodeGxDisplayList(dl.data());
        ASSERT_EQ(verts.size(), 3u);
    }
}

TEST(HalAndIoTest, LibndsAffineRotationParityMatchesInverseTextureMatrix)
{
    struct Case
    {
        int degrees;
        int16_t expectedAngle15;
        double pa;
        double pb;
        double pc;
        double pd;
        double rightSrcX;
        double rightSrcY;
        double downSrcX;
        double downSrcY;
    };

    // libnds bgSetRotateScale / oamRotateScale inverse texture matrix:
    //   pa = +cos(a), pb = -sin(a), pc = +sin(a), pd = +cos(a)
    //   srcX = dx * pa + dy * pb, srcY = dx * pc + dy * pd
    const Case cases[] = {
        {0, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 0.0, 1.0},
        {90, 8192, 0.0, -1.0, 1.0, 0.0, 0.0, 1.0, -1.0, 0.0},
        {180, 16384, -1.0, 0.0, 0.0, -1.0, -1.0, 0.0, 0.0, -1.0},
        {270, 24576, 0.0, 1.0, -1.0, 0.0, 0.0, -1.0, 1.0, 0.0},
    };

    for (const auto& c : cases)
    {
        const int16_t angle15 = aegis::hal::degreesToAngle15(c.degrees);
        EXPECT_EQ(angle15, c.expectedAngle15);

        const double rad = (static_cast<double>(angle15) * 2.0 * std::numbers::pi) / 32768.0;
        const double pa = std::cos(rad);
        const double pb = -std::sin(rad);
        const double pc = std::sin(rad);
        const double pd = std::cos(rad);

        EXPECT_NEAR(pa, c.pa, 1e-6);
        EXPECT_NEAR(pb, c.pb, 1e-6);
        EXPECT_NEAR(pc, c.pc, 1e-6);
        EXPECT_NEAR(pd, c.pd, 1e-6);

        // Screen right edge vector (+1, 0) -> texture space
        EXPECT_NEAR(1.0 * pa + 0.0 * pb, c.rightSrcX, 1e-6);
        EXPECT_NEAR(1.0 * pc + 0.0 * pd, c.rightSrcY, 1e-6);
        // Screen down edge vector (0, +1) -> texture space
        EXPECT_NEAR(0.0 * pa + 1.0 * pb, c.downSrcX, 1e-6);
        EXPECT_NEAR(0.0 * pc + 1.0 * pd, c.downSrcY, 1e-6);
    }
}

TEST(HalAndIoTest, AudioSystemQoaDurationOver12SecondsDoesNotOverflowFixedPoint)
{
    ScopedTempDir tmpDir("qoa_duration_test");
    const std::filesystem::path qoaPath = tmpDir.path / "synthetic_60s.qoa";

    // Build a valid 16-byte QOA header (QOA_MIN_FILESIZE = 16):
    //   [0..3]  magic = "qoaf"
    //   [4..7]  samples = 2,646,000 (big-endian) -> 60.0s @ 44,100 Hz
    //   [8]     channels = 2
    //   [9..11] samplerate = 44,100 (24-bit big-endian)
    //   [12..15] frame samples/size = 0 (header decode only inspects magic/samples/channels/samplerate)
    constexpr uint32_t kSamples = 2646000u;
    constexpr uint32_t kSampleRate = 44100u;
    const uint8_t qoaHeader[16] = {
        'q',
        'o',
        'a',
        'f',
        static_cast<uint8_t>((kSamples >> 24) & 0xFFu),
        static_cast<uint8_t>((kSamples >> 16) & 0xFFu),
        static_cast<uint8_t>((kSamples >> 8) & 0xFFu),
        static_cast<uint8_t>(kSamples & 0xFFu),
        2u,
        static_cast<uint8_t>((kSampleRate >> 16) & 0xFFu),
        static_cast<uint8_t>((kSampleRate >> 8) & 0xFFu),
        static_cast<uint8_t>(kSampleRate & 0xFFu),
        0u,
        0u,
        0u,
        0u,
    };

    {
        FILE* f = std::fopen(qoaPath.string().c_str(), "wb");
        ASSERT_NE(f, nullptr);
        const size_t written = std::fwrite(qoaHeader, 1, sizeof(qoaHeader), f);
        std::fclose(f);
        ASSERT_EQ(written, sizeof(qoaHeader));
    }

    entt::registry registry;
    aegis::audio::init(registry);
    aegis::audio::registerAudio(registry, qoaPath.string(), ae::q20_12_t{0}, ae::q20_12_t{-1});

    const ae::q20_12_t duration = aegis::audio::getDuration(registry);
    EXPECT_NEAR(static_cast<double>(duration), 60.0, 1e-3);

    aegis::audio::shutdown(registry);
}

TEST(HalAndIoTest, Display2DNullBitmapSurfaceSupportsFull16bppBounds)
{
    using namespace aegis::hal;

    EXPECT_EQ(getBitmapSurface(-1), nullptr);
    EXPECT_EQ(getBitmapSurface(8), nullptr);

    const int bg = initBg(Screen::MAIN, 3, BgFormat::BMP_16, 0, 0, 0);
    ASSERT_GE(bg, 0);

    uint16_t* surface = getBitmapSurface(bg);
    ASSERT_NE(surface, nullptr);

    constexpr size_t kLastVisiblePixel = 191u * 256u + 255u;
    constexpr size_t kLastStridePixel = 256u * 256u - 1u;
    surface[0] = 0x801Fu;
    surface[kLastVisiblePixel] = 0x83E0u;
    surface[kLastStridePixel] = 0xFC00u;

    EXPECT_EQ(surface[0], 0x801Fu);
    EXPECT_EQ(surface[kLastVisiblePixel], 0x83E0u);
    EXPECT_EQ(surface[kLastStridePixel], 0xFC00u);

    clearBitmapSurface(bg, 256u * 256u * sizeof(uint16_t));
    EXPECT_EQ(surface[0], 0u);
    EXPECT_EQ(surface[kLastVisiblePixel], 0u);
    EXPECT_EQ(surface[kLastStridePixel], 0u);
}

TEST(HalAndIoTest, MathUtilsEaseInOutCubicMatchesExpectedCurve)
{
    using aegis::math::ease;
    using aegis::math::EaseMode;

    EXPECT_NEAR(static_cast<double>(ease(EaseMode::IN_OUT_CUBIC, ae::q20_12_t{-0.5})), 0.0, 1e-3);
    EXPECT_NEAR(static_cast<double>(ease(EaseMode::IN_OUT_CUBIC, ae::q20_12_t{0.0})), 0.0, 1e-3);
    EXPECT_NEAR(static_cast<double>(ease(EaseMode::IN_OUT_CUBIC, ae::q20_12_t{0.25})), 0.0625, 1e-2);
    EXPECT_NEAR(static_cast<double>(ease(EaseMode::IN_OUT_CUBIC, ae::q20_12_t{0.5})), 0.5, 1e-2);
    EXPECT_NEAR(static_cast<double>(ease(EaseMode::IN_OUT_CUBIC, ae::q20_12_t{0.75})), 0.9375, 1e-2);
    EXPECT_NEAR(static_cast<double>(ease(EaseMode::IN_OUT_CUBIC, ae::q20_12_t{1.0})), 1.0, 1e-3);
    EXPECT_NEAR(static_cast<double>(ease(EaseMode::IN_OUT_CUBIC, ae::q20_12_t{1.5})), 1.0, 1e-3);
}

TEST(HalAndIoTest, ThreadHalSpawnsYieldsAndJoinsWithExitCode)
{
    int value = 21;
    auto worker = [](void* arg) -> int
    {
        int* v = static_cast<int*>(arg);
        *v *= 2;
        aegis::hal::yieldThread();
        return 7;
    };

    const aegis::hal::TaskHandle task = aegis::hal::spawnTask(worker, &value, 8192);
    ASSERT_NE(task, 0u);
    EXPECT_TRUE(aegis::hal::isTaskDone(task));
    EXPECT_EQ(aegis::hal::joinTask(task), 7);
    EXPECT_EQ(value, 42);
    EXPECT_EQ(aegis::hal::spawnTask(nullptr, nullptr), 0u);
    EXPECT_TRUE(aegis::hal::isTaskDone(0u));
    EXPECT_EQ(aegis::hal::joinTask(0u), 0);
}

TEST(HalAndIoTest, OpenAssetFileBufferSupportsFlatAndDirectoryGroupedPaths)
{
    const std::filesystem::path tempRoot = std::filesystem::temp_directory_path() / "aegis_open_asset_buf_test";
    std::filesystem::remove_all(tempRoot);
    std::filesystem::create_directories(tempRoot / "sprites" / "hero");

    const std::string flatBytes = "FLAT";
    const std::string dirBytes = "DIR_GROUPED";
    {
        std::ofstream f(tempRoot / "flat_asset.img.bin", std::ios::binary);
        f.write(flatBytes.data(), static_cast<std::streamsize>(flatBytes.size()));
    }
    {
        std::ofstream f(tempRoot / "sprites" / "hero" / "hero.img.bin", std::ios::binary);
        f.write(dirBytes.data(), static_cast<std::streamsize>(dirBytes.size()));
    }

    const std::string prevBase = aegis::io::getBasePath();
    aegis::io::setBasePath(tempRoot.string() + "/");

    FileBuffer flatBuf = aegis::io::openAssetFileBuffer("flat_asset", ".img.bin");
    ASSERT_NE(flatBuf.get(), nullptr);
    EXPECT_EQ(flatBuf.length(), flatBytes.size());
    EXPECT_EQ(std::memcmp(flatBuf.get(), flatBytes.data(), flatBytes.size()), 0);

    FileBuffer dirBuf = aegis::io::openAssetFileBuffer("sprites/hero", ".img.bin");
    ASSERT_NE(dirBuf.get(), nullptr);
    EXPECT_EQ(dirBuf.length(), dirBytes.size());
    EXPECT_EQ(std::memcmp(dirBuf.get(), dirBytes.data(), dirBytes.size()), 0);

    FileBuffer missingBuf = aegis::io::openAssetFileBuffer("does_not_exist", ".img.bin");
    EXPECT_EQ(missingBuf.get(), nullptr);
    EXPECT_EQ(missingBuf.length(), 0u);

    aegis::io::setBasePath(prevBase);
    std::filesystem::remove_all(tempRoot);
}

TEST(HalAndIoTest, GraphicLoadFlagsSkipsUnusedCompanionFiles)
{
    ScopedTempDir tmpDir("graphic_flags_test");
    const std::string tileBytes = "TILE_DATA_1234";
    const std::string palBytes = "PAL_DATA";
    const std::string mapBytes = "MAP_DATA";
    {
        std::ofstream f(tmpDir.path / "sprite.img.bin", std::ios::binary);
        f.write(tileBytes.data(), static_cast<std::streamsize>(tileBytes.size()));
    }
    {
        std::ofstream f(tmpDir.path / "sprite.pal.bin", std::ios::binary);
        f.write(palBytes.data(), static_cast<std::streamsize>(palBytes.size()));
    }
    {
        std::ofstream f(tmpDir.path / "sprite.map.bin", std::ios::binary);
        f.write(mapBytes.data(), static_cast<std::streamsize>(mapBytes.size()));
    }

    ScopedBasePathGuard baseGuard(tmpDir.path.generic_string() + "/");

    using aegis::resources::GraphicLoader;
    using aegis::resources::GraphicLoadFlags;

    const auto tilesOnly = GraphicLoader::loadGraphicBuffers("sprite", GraphicLoadFlags::TILES);
    EXPECT_NE(tilesOnly.tiles.get(), nullptr);
    EXPECT_EQ(tilesOnly.tiles.length(), tileBytes.size());
    EXPECT_EQ(tilesOnly.pal.get(), nullptr);
    EXPECT_EQ(tilesOnly.map.get(), nullptr);

    const auto tilesAndPal = GraphicLoader::loadGraphicBuffers("sprite", GraphicLoadFlags::TILES_AND_PALETTE);
    EXPECT_NE(tilesAndPal.tiles.get(), nullptr);
    EXPECT_NE(tilesAndPal.pal.get(), nullptr);
    EXPECT_EQ(tilesAndPal.pal.length(), palBytes.size());
    EXPECT_EQ(tilesAndPal.map.get(), nullptr);

    const auto allBufs = GraphicLoader::loadGraphicBuffers("sprite", GraphicLoadFlags::ALL);
    EXPECT_NE(allBufs.tiles.get(), nullptr);
    EXPECT_NE(allBufs.pal.get(), nullptr);
    EXPECT_NE(allBufs.map.get(), nullptr);
    EXPECT_EQ(allBufs.map.length(), mapBytes.size());
}

TEST(HalAndIoTest, DecompressLzssRoundTripAndInvalidHeaderRejection)
{
    // Encode "ABCDABCDAB" (10 bytes) in Nintendo Type 0x10 LZ77:
    // Header: 0x10, size = 10 (0x0A, 0x00, 0x00)
    // Flags byte: 0b00001000 = 0x08 (4 literals 'A','B','C','D', then 1 back-ref len=6 disp=4 -> b1=0x30, b2=0x03)
    const uint8_t compressed[] = {0x10u, 0x0Au, 0x00u, 0x00u, 0x08u, 'A', 'B', 'C', 'D', 0x30u, 0x03u};

    const FileBuffer decoded = aegis::io::decompressLzssBuffer(compressed, sizeof(compressed));
    ASSERT_NE(decoded.get(), nullptr);
    ASSERT_EQ(decoded.length(), 10u);
    EXPECT_EQ(std::memcmp(decoded.get(), "ABCDABCDAB", 10u), 0);

    // Invalid magic byte (0x11 instead of 0x10) must be rejected
    const uint8_t badMagic[] = {0x11u, 0x04u, 0x00u, 0x00u, 0x00u, 'A', 'B', 'C', 'D'};
    const FileBuffer badDecoded = aegis::io::decompressLzssBuffer(badMagic, sizeof(badMagic));
    EXPECT_EQ(badDecoded.get(), nullptr);
    EXPECT_EQ(badDecoded.length(), 0u);

    // Truncated stream must be rejected
    const uint8_t truncated[] = {0x10u, 0x10u, 0x00u, 0x00u, 0x00u, 'A'};
    const FileBuffer truncDecoded = aegis::io::decompressLzssBuffer(truncated, sizeof(truncated));
    EXPECT_EQ(truncDecoded.get(), nullptr);
}

TEST(HalAndIoTest, PreloadUISpriteGroupAssetsAndLoadSceneFromBuffer)
{
    ScopedTempDir tmpDir("preload_and_scene_buf_test");
    const std::string tileBytes = "BUST_TILES";
    const std::string palBytes = "BUST_PAL";
    {
        std::ofstream f(tmpDir.path / "bust_a.img.bin", std::ios::binary);
        f.write(tileBytes.data(), static_cast<std::streamsize>(tileBytes.size()));
    }
    {
        std::ofstream f(tmpDir.path / "bust_a.pal.bin", std::ios::binary);
        f.write(palBytes.data(), static_cast<std::streamsize>(palBytes.size()));
    }

    ScopedBasePathGuard baseGuard(tmpDir.path.generic_string() + "/");

    const etl::string_view paths[] = {"bust_a", "bust_a"};
    preloadUISpriteGroupAssets(etl::span<const etl::string_view>(paths, 2));
    EXPECT_TRUE(isUISpriteGroupPreloadDone());
    finishUISpriteGroupPreload();
    aegis::hal::waitForDma();

    // Build a minimal valid FlatBuffers SceneDef in memory and load via loadSceneFromBuffer
    flatbuffers::FlatBufferBuilder fbb(128);
    const auto sceneOff = Scenes::CreateSceneDef(fbb);
    fbb.Finish(sceneOff);

    std::vector<std::uint8_t> bytes(fbb.GetBufferPointer(), fbb.GetBufferPointer() + fbb.GetSize());
    entt::registry registry;
    EXPECT_TRUE(loadSceneFromBuffer(registry, std::move(bytes)));
    EXPECT_NE(getActiveSceneDef(registry), nullptr);

    // Empty / corrupted buffers must fail without crashing
    std::vector<std::uint8_t> emptyBytes;
    EXPECT_FALSE(loadSceneFromBuffer(registry, std::move(emptyBytes)));
    unloadScene(registry);
}
