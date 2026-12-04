/**
 * @file migrationSmokeTest.cpp
 * @brief Host-side smoke tests for platform-independent migrated Aegis Engine 2 types & utilities.
 */

#include "core/geometry.hpp"
#include "types/CameraTypes.hpp"
#include "types/SaveTypes.hpp"
#include "types/uiTypes.hpp"

#include <gtest/gtest.h>

TEST(MigrationSmokeTest, GeometryPointAndVec3)
{
    Point2D<int> p(3, 4);
    EXPECT_EQ(p.x, 3);
    EXPECT_EQ(p.z, 4);

    Vec3<ae::q20_12_t> v{ae::q20_12_t{1}, ae::q20_12_t{2}, ae::q20_12_t{3}};
    EXPECT_EQ(v.x, ae::q20_12_t{1});
    EXPECT_EQ(v.y, ae::q20_12_t{2});
    EXPECT_EQ(v.z, ae::q20_12_t{3});
}

TEST(MigrationSmokeTest, SaveTypesVersionEqualityAndHeader)
{
    GameVersion v1{2, 0, 0};
    GameVersion v2{2, 0, 0};
    GameVersion v3{2, 1, 0};

    EXPECT_EQ(v1, v2);
    EXPECT_NE(v1, v3);

    SaveHeader header{v1};
    EXPECT_EQ(header.version, v2);
}

TEST(MigrationSmokeTest, CameraTypesDefaultsAndPath)
{
    CameraConfig cfg{};
    EXPECT_EQ(cfg.mode, CameraMode::Follow);
    EXPECT_FALSE(cfg.isRotationLocked);

    CameraPath path{};
    path.keyframes.push_back(CameraKeyframe{0, {}, {}});
    path.keyframes.push_back(CameraKeyframe{60, {ae::q20_12_t{1}, ae::q20_12_t{2}, ae::q20_12_t{3}}, {}});
    EXPECT_EQ(path.keyframes.size(), 2u);
}

TEST(MigrationSmokeTest, UIWidgetStructsAndListSelection)
{
    UIImage img{"graphics/bg", 256, 192, false};
    EXPECT_EQ(img.width, 256);

    UISprite sprite{"graphics/portraits", 1, 2, 1, false, false};
    EXPECT_EQ(sprite.spriteType, 1);
    EXPECT_EQ(sprite.spriteVariant, 2);

    UITextBox box{};
    box.text = "Hello Aegis 2";
    box.typewriter = true;
    EXPECT_TRUE(box.typewriter);

    UIList list{};
    list.items.push_back("Attack");
    list.items.push_back("Skill");
    EXPECT_EQ(list.items.size(), 2u);
    EXPECT_EQ(list.selectedIndex, 0);

    UIProgressBar bar{50, 100, 64, 8, 237, 235};
    EXPECT_EQ(bar.current, 50);
    EXPECT_EQ(bar.max, 100);

    UITouchArea touch{100, 40, {}};
    EXPECT_EQ(touch.width, 100);

    UIMenuContainer menu{"Pause", true, {}};
    EXPECT_TRUE(menu.active);
}
