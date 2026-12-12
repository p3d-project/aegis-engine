/**
 * @file    PureEcsSystemsTest.cpp
 * @brief   Tests that ECS systems mutate FlatBuffers components in-place and own all runtime behavior.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "components_generated.h"
#include "hal/Input.hpp"
#include "systems/MovementSystem.hpp"
#include "systems/TextSystem.hpp"

#include <array>
#include <entt/entt.hpp>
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

TEST(MovementSystemTest, UpdatesFlatBuffersTransformInPlace)
{
    std::array<uint16_t, 25> tiles{};
    Components::Transform transform{0, 0, 0, 0};
    entt::registry registry;
    const entt::entity entity = registry.create();
    registry.emplace<Components::Transform*>(entity, &transform);
    auto& state = registry.emplace<MovementRuntimeState>(entity);
    aegis::movement::configure(state, makeOpenFloor(tiles.data(), 5, 5));
    aegis::movement::start(state);

    movementSystem(registry, ae::q20_12_t{0}, aegis::hal::keyBit(aegis::hal::Key::UP), nullptr, false);

    EXPECT_NE(transform.z(), 0);
    EXPECT_EQ(transform.x(), kOne.raw_value() * 2);
    EXPECT_EQ(transform.z(), aegis::movement::getPosition(state).z.raw_value());
}

TEST(MovementSystemTest, InactiveStateIsNotUpdated)
{
    std::array<uint16_t, 25> tiles{};
    entt::registry registry;
    const entt::entity entity = registry.create();
    auto& state = registry.emplace<MovementRuntimeState>(entity);
    aegis::movement::configure(state, makeOpenFloor(tiles.data(), 5, 5));

    movementSystem(registry, ae::q20_12_t{0}, aegis::hal::keyBit(aegis::hal::Key::UP), nullptr, false);

    EXPECT_EQ(aegis::movement::getPosition(state).z, kOne * ae::q20_12_t{2});
}

TEST(MovementSystemTest, CollisionTilesBlockMovement)
{
    std::array<uint16_t, 25> tiles{};
    tiles[3 * 5 + 2] = static_cast<uint16_t>(TileType::COLLISION);
    MovementRuntimeState state;
    MovementConfig cfg = makeOpenFloor(tiles.data(), 5, 5);
    cfg.speed = kOne;
    aegis::movement::configure(state, cfg);

    EXPECT_FALSE(aegis::movement::isTileWalkable(state, kOne * ae::q20_12_t{2}, kOne * ae::q20_12_t{3}));
    EXPECT_TRUE(aegis::movement::isTileWalkable(state, kOne * ae::q20_12_t{1}, kOne * ae::q20_12_t{1}));
    EXPECT_EQ(aegis::movement::getTileAt(state, 2, 3), TileType::COLLISION);
    EXPECT_EQ(aegis::movement::getTileAt(state, -1, 0), TileType::NO_COLLISION);
}

TEST(MovementSystemTest, LandingsAndStairsDefineGroundHeight)
{
    MovementRuntimeState state;
    const HeightRegion landing{ae::q20_12_t{0}, kOne, ae::q20_12_t{0}, kOne, kOne * ae::q20_12_t{3}};
    const StairSegment stair{
        ae::q20_12_t{2}, ae::q20_12_t{0}, ae::q20_12_t{4}, ae::q20_12_t{0}, kOne, ae::q20_12_t{0}, kOne};
    MovementConfig cfg;
    cfg.landings = &landing;
    cfg.landingCount = 1;
    cfg.stairs = &stair;
    cfg.stairCount = 1;
    aegis::movement::configure(state, cfg);

    EXPECT_EQ(aegis::movement::getGroundHeight(state, ae::q20_12_t{0}, ae::q20_12_t{0}), kOne * ae::q20_12_t{3});
    EXPECT_EQ(aegis::movement::getGroundHeight(state, kOne * ae::q20_12_t{9}, kOne * ae::q20_12_t{9}), cfg.baseHeight);
}

TEST(TextSystemTest, InactiveAndUnconfiguredStatesAreSafe)
{
    entt::registry registry;
    const entt::entity entity = registry.create();
    auto& text = registry.emplace<TextRuntimeState>(entity);

    textSystem(registry, ae::q20_12_t{0});

    EXPECT_FALSE(text.active);
    EXPECT_TRUE(aegis::text::appearTextDone(text));
    EXPECT_FALSE(aegis::text::appearTextPaused(text));
    EXPECT_EQ(aegis::text::getGlyph(text, 'A'), nullptr);
}

TEST(TextSystemTest, ResetDeactivatesAndClearsAppearingText)
{
    TextRuntimeState text;
    text.active = true;
    aegis::text::reset(text);
    EXPECT_FALSE(text.active);
    EXPECT_EQ(text.appearingText, nullptr);
    EXPECT_EQ(text.font, nullptr);
}
