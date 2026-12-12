/**
 * @file    MemoryAndResourcesTest.cpp
 * @brief   Tests LinearArena, ResourceManager caching, palette deduplication, and scope-based release.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "memory/MemoryArena.hpp"
#include "memory/ScopedHandles.hpp"
#include "resources/ResourceManager.hpp"
#include "utils/IOUtils.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>

using aegis::mem::LinearArena;
using aegis::mem::MemoryManager;
using aegis::mem::ResourceScope;
using aegis::resources::ResourceManager;
using aegis::resources::StorageMount;

TEST(LinearArenaTest, AlignsAllocationsAndTracksUsage)
{
    LinearArena arena(256u);
    std::uint8_t* a = arena.allocate(3u, 1u);
    std::uint8_t* b = arena.allocate(8u, 8u);
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(b) % 8u, 0u);
    EXPECT_GE(arena.used(), 11u);
    EXPECT_EQ(arena.capacity(), 256u);
}

TEST(LinearArenaTest, ReturnsNullWhenExhaustedAndResetReclaimsEverything)
{
    LinearArena arena(64u);
    ASSERT_NE(arena.allocate(64u, 1u), nullptr);
    EXPECT_EQ(arena.allocate(1u, 1u), nullptr);
    EXPECT_EQ(arena.highWaterMark(), 64u);

    arena.reset();
    EXPECT_EQ(arena.used(), 0u);
    EXPECT_NE(arena.allocate(32u, 1u), nullptr);
    EXPECT_EQ(arena.highWaterMark(), 64u);
}

TEST(ScopedHandlesTest, UniqueTextureIsMoveOnlyAndTransfersOwnership)
{
    aegis::mem::UniqueTexture empty;
    EXPECT_FALSE(static_cast<bool>(empty));
    aegis::mem::UniqueTexture moved(std::move(empty));
    EXPECT_FALSE(static_cast<bool>(moved));
    EXPECT_FALSE(std::is_copy_constructible_v<aegis::mem::UniqueTexture>);
}

TEST(ResourceManagerTest, ResolvesAbsoluteAndPrefixedPathsUnchanged)
{
    EXPECT_EQ(aegis::resources::resolveStoragePath("/tmp/x.bin"), "/tmp/x.bin");
    EXPECT_EQ(aegis::resources::resolveStoragePath("nitro:/x.bin"), "nitro:/x.bin");
    EXPECT_EQ(aegis::resources::resolveStoragePath("./data/x.bin"), "./data/x.bin");
    EXPECT_TRUE(aegis::resources::resolveStoragePath("").empty());
}

TEST(ResourceManagerTest, LoadBinaryCachesByPathAndIsReleasedWithScene)
{
    const std::string path = std::string(::testing::TempDir()) + "aegis_resource_bin.bin";
    {
        std::ofstream out(path, std::ios::binary);
        const char bytes[] = {1, 2, 3, 4};
        out.write(bytes, sizeof(bytes));
    }

    MemoryManager memory(4096u, 4096u);
    ResourceManager resources(memory);

    const auto first = resources.loadBinary(path, ResourceScope::Scene);
    const auto second = resources.loadBinary(path, ResourceScope::Scene);
    ASSERT_TRUE(first.isValid());
    EXPECT_EQ(first.index, second.index);
    EXPECT_EQ(resources.stats().cacheHits, 1u);

    std::size_t size = 0u;
    const std::uint8_t* data = resources.getBinaryData(first, &size);
    ASSERT_NE(data, nullptr);
    EXPECT_EQ(size, 4u);
    EXPECT_EQ(data[2], 3u);

    resources.releaseScope(ResourceScope::Scene);
    EXPECT_EQ(resources.getBinaryData(first), nullptr);
    EXPECT_EQ(memory.sceneArena().used(), 0u);
    std::remove(path.c_str());
}

TEST(ResourceManagerTest, IdenticalPalettesAreDeduplicatedAcrossGraphics)
{
    MemoryManager memory(4096u, 4096u);
    ResourceManager resources(memory);

    const std::array<std::uint8_t, 8> tilesA{1, 1, 1, 1, 1, 1, 1, 1};
    const std::array<std::uint8_t, 8> tilesB{2, 2, 2, 2, 2, 2, 2, 2};
    const std::array<std::uint8_t, 32> palette{9, 8, 7, 6, 5, 4, 3, 2, 1};

    const auto a =
        resources.loadGraphicFromMemory("a", tilesA.data(), tilesA.size(), palette.data(), palette.size(), nullptr, 0u);
    const auto b =
        resources.loadGraphicFromMemory("b", tilesB.data(), tilesB.size(), palette.data(), palette.size(), nullptr, 0u);
    ASSERT_TRUE(a.isValid());
    ASSERT_TRUE(b.isValid());

    const GraphicAsset* assetA = resources.getGraphic(a);
    const GraphicAsset* assetB = resources.getGraphic(b);
    ASSERT_NE(assetA, nullptr);
    ASSERT_NE(assetB, nullptr);
    EXPECT_EQ(assetA->pal, assetB->pal);
    EXPECT_NE(assetA->tiles, assetB->tiles);
    EXPECT_EQ(resources.stats().uniquePalettes, 1u);
    EXPECT_EQ(resources.stats().deduplicatedPaletteHits, 1u);
}

TEST(ResourceManagerTest, SceneReleaseInvalidatesHandlesButPersistentSurvives)
{
    MemoryManager memory(4096u, 4096u);
    ResourceManager resources(memory);

    const std::array<std::uint8_t, 8> tiles{1, 2, 3, 4, 5, 6, 7, 8};
    const auto scene = resources.loadGraphicFromMemory(
        "scene", tiles.data(), tiles.size(), nullptr, 0u, nullptr, 0u, ResourceScope::Scene);
    const auto persistent = resources.loadGraphicFromMemory(
        "persistent", tiles.data(), tiles.size(), nullptr, 0u, nullptr, 0u, ResourceScope::Persistent);
    ASSERT_NE(resources.getGraphic(scene), nullptr);

    resources.releaseScope(ResourceScope::Scene);

    EXPECT_EQ(resources.getGraphic(scene), nullptr);
    ASSERT_NE(resources.getGraphic(persistent), nullptr);
    EXPECT_EQ(static_cast<const std::uint8_t*>(resources.getGraphic(persistent)->tiles)[7], 8u);
    EXPECT_EQ(memory.sceneArena().used(), 0u);
}

TEST(ResourceManagerTest, LoadGraphicAssetReturnsEmptyAssetForMissingFiles)
{
    MemoryManager memory(4096u, 4096u);
    ResourceManager resources(memory);
    const GraphicAsset asset = resources.loadGraphicAsset("/nonexistent/aegis_missing_graphic");
    EXPECT_EQ(asset.id, -1);
    EXPECT_EQ(asset.tiles, nullptr);
}

TEST(ResourceManagerTest, LoadGraphicResolvesDirectoryStyleReferences)
{
    namespace fs = std::filesystem;
    const fs::path root = fs::path(::testing::TempDir()) / "aegis_gfx_dir";
    fs::create_directories(root / "bg" / "sky");
    for (const char* suffix : {".img.bin", ".pal.bin"})
    {
        std::ofstream out(root / "bg" / "sky" / (std::string("sky") + suffix), std::ios::binary);
        const char bytes[] = {1, 2, 3, 4, 5, 6, 7, 8};
        out.write(bytes, sizeof(bytes));
    }

    aegis::io::setBasePath(root.string() + "/");
    MemoryManager memory(4096u, 4096u);
    ResourceManager resources(memory);
    const GraphicAsset asset = resources.loadGraphicAsset("bg/sky");
    EXPECT_GT(asset.id, -1);
    ASSERT_NE(asset.tiles, nullptr);
    EXPECT_EQ(asset.tilesLen, 8u);
    EXPECT_NE(asset.pal, nullptr);
    aegis::io::setBasePath("");
    fs::remove_all(root);
}
