#include "hal/Display2D.hpp"
#include "hal/Input.hpp"
#include "platform/sdl3/GxDecoderSdl3.hpp"
#include "utils/IOUtils.hpp"
#include "utils/MathUtils.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <gtest/gtest.h>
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
    namespace fs = std::filesystem;
    const fs::path tmpDir = fs::temp_directory_path() / "aegis_io_test";
    fs::create_directories(tmpDir);
    const fs::path filePath = tmpDir / "sample.bin";
    const char payload[] = "AEGIS_IO_OK";
    {
        FILE* f = std::fopen(filePath.string().c_str(), "wb");
        ASSERT_NE(f, nullptr);
        ASSERT_EQ(std::fwrite(payload, 1, sizeof(payload) - 1, f), sizeof(payload) - 1);
        std::fclose(f);
    }

    const std::string prevBase = aegis::io::getBasePath();
    aegis::io::setBasePath(tmpDir.generic_string() + "/");

    uint32_t loadedSize = 0;
    void* ram = aegis::io::loadToRAM("sample.bin", &loadedSize);
    ASSERT_NE(ram, nullptr);
    ASSERT_EQ(loadedSize, sizeof(payload) - 1);
    EXPECT_EQ(std::memcmp(ram, payload, loadedSize), 0);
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

    aegis::io::setBasePath(prevBase);
    fs::remove_all(tmpDir);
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
