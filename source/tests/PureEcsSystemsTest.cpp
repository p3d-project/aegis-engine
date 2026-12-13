/**
 * @file    PureEcsSystemsTest.cpp
 * @brief   Tests pure ECS MovementSystem, TextSystem, and RAII GraphicLoader behavior.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "components/Movement.hpp"
#include "components/TextLayer.hpp"
#include "components/Transform.hpp"
#include "hal/Input.hpp"
#include "resources/GraphicLoader.hpp"
#include "systems/MovementSystem.hpp"
#include "systems/TextSystem.hpp"
#include "utils/IOUtils.hpp"

#include <array>
#include <entt/entt.hpp>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>

namespace
{
constexpr ae::q20_12_t kOne = ae::q20_12_t::from_raw_value(4096);

MovementConfig makeOpenFloor(const uint16_t* tiles, int width, int height)
{
    MovementConfig cfg;
    cfg.mapWidth = width;
    cfg.mapHeight = height;
    cfg.collisionMap = tiles;
    cfg.tileSize = kOne;
    cfg.characterSize = {ae::q20_12_t::from_raw_value(410), ae::q20_12_t::from_raw_value(410)};
    cfg.speed = ae::q20_12_t::from_raw_value(100);
    cfg.characterTranslate = {kOne * ae::q20_12_t{2}, kOne * ae::q20_12_t{2}};
    return cfg;
}
} // namespace

TEST(MovementSystemTest, UpdatesCppPodTransformInPlace)
{
    std::array<uint16_t, 25> tiles{};
    entt::registry registry;
    const entt::entity entity = registry.create();
    registry.emplace<aegis::components::Transform>(entity);
    auto& movement = registry.emplace<aegis::components::Movement>(entity);
    aegis::movement::configure(movement, makeOpenFloor(tiles.data(), 5, 5));
    aegis::movement::start(movement);

    movementSystem(registry, ae::q20_12_t{0}, aegis::hal::keyBit(aegis::hal::Key::UP), nullptr, false);

    const auto& transform = registry.get<aegis::components::Transform>(entity);
    EXPECT_NE(transform.z, ae::q20_12_t{0});
    EXPECT_EQ(transform.x, kOne * ae::q20_12_t{2});
    EXPECT_EQ(transform.z, aegis::movement::getPosition(movement).z);
}

TEST(MovementSystemTest, CollisionAndLandingsWorkCorrectly)
{
    std::array<uint16_t, 25> tiles{};
    tiles[3 * 5 + 2] = static_cast<uint16_t>(TileType::COLLISION);
    aegis::components::Movement movement;
    const HeightRegion landing{ae::q20_12_t{0}, kOne, ae::q20_12_t{0}, kOne, kOne * ae::q20_12_t{3}};
    MovementConfig cfg = makeOpenFloor(tiles.data(), 5, 5);
    cfg.landings = &landing;
    cfg.landingCount = 1;
    aegis::movement::configure(movement, cfg);

    EXPECT_FALSE(aegis::movement::isTileWalkable(movement, kOne * ae::q20_12_t{2}, kOne * ae::q20_12_t{3}));
    EXPECT_EQ(aegis::movement::getGroundHeight(movement, ae::q20_12_t{0}, ae::q20_12_t{0}), kOne * ae::q20_12_t{3});
}

TEST(TextSystemTest, UnconfiguredAndResetLayersAreSafe)
{
    entt::registry registry;
    const entt::entity entity = registry.create();
    auto& text = registry.emplace<aegis::components::TextLayer>(entity);
    text.active = true;

    textSystem(registry, ae::q20_12_t{0});
    EXPECT_TRUE(aegis::text::appearTextDone(text));
    EXPECT_EQ(aegis::text::getGlyph(text, 'A'), nullptr);

    aegis::text::reset(text);
    EXPECT_FALSE(text.active);
}

TEST(GraphicLoaderTest, LoadsDirectoryStylePathsAndUnloadsImmediately)
{
    namespace fs = std::filesystem;
    const fs::path root = fs::path(::testing::TempDir()) / "aegis_graphic_loader_test";
    fs::create_directories(root / "bg" / "sky");
    for (const char* suffix : {".img.bin", ".pal.bin"})
    {
        std::ofstream out(root / "bg" / "sky" / (std::string("sky") + suffix), std::ios::binary);
        const char bytes[] = {1, 2, 3, 4, 5, 6, 7, 8};
        out.write(bytes, sizeof(bytes));
    }

    aegis::io::setBasePath(root.string() + "/");
    aegis::resources::GraphicLoader loader;

    GraphicAsset asset = loader.loadGraphic("bg/sky");
    EXPECT_GT(asset.id, -1);
    ASSERT_NE(asset.tiles, nullptr);
    EXPECT_EQ(asset.tilesLen, 8u);
    ASSERT_NE(asset.pal, nullptr);
    EXPECT_EQ(loader.activeCount(), 1u);

    loader.unloadGraphic(asset);
    EXPECT_EQ(asset.id, -1);
    EXPECT_EQ(asset.tiles, nullptr);
    EXPECT_EQ(loader.activeCount(), 0u);

    aegis::io::setBasePath("");
    fs::remove_all(root);
}
