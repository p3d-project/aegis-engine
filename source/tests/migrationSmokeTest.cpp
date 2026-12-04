/**
 * @file migrationSmokeTest.cpp
 * @brief Host-side smoke tests for platform-independent migrated Aegis Engine 2 types & utilities.
 */

#include "core/geometry.hpp"
#include "scene.hpp"
#include "scenes_generated.h"
#include "types/CameraTypes.hpp"
#include "types/SaveTypes.hpp"
#include "types/uiTypes.hpp"

#include <entt/entt.hpp>
#include <flatbuffers/flatbuffers.h>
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

TEST(MigrationSmokeTest, FlatBuffersScenePopulatesTypedEntitiesAndContext)
{
    flatbuffers::FlatBufferBuilder fbb;

    const auto sceneData = Scenes::CreateSceneDataDirect(fbb, "FlatBuffers Smoke Scene");
    const auto view3d = Types::CreateView3DConfig(fbb);
    const auto env = Types::CreateEnvironmentConfigDirect(fbb, "dorm", "dorm.bin");
    const auto sceneCam = Types::CreateCameraConfig(fbb, Types::CameraMode_CCTV);
    const auto sceneMusic = Types::CreateMusicConfigDirect(fbb, "bgm_test", 0, -4096);

    const auto entityModel = Types::CreateModelConfigDirect(fbb, "models/hero.mdl3");
    const auto entityMove = Types::CreateMovementConfig(fbb);
    const auto entityText = Types::CreateTextConfigDirect(fbb, "fonts/default", 12);
    const auto entitySprite = Types::CreateSpriteConfigDirect(fbb, "graphics/portrait", 1, 2);

    const auto entity = Scenes::CreateEntityDirect(
        fbb, "Hero", nullptr, nullptr, nullptr, 0, entityMove, entityModel, 0, entitySprite, entityText, 0, 0);

    std::vector<flatbuffers::Offset<Scenes::Entity>> entities{entity};
    const auto sceneDefOffset =
        Scenes::CreateSceneDefDirect(fbb, 42, sceneData, 0, &entities, view3d, env, sceneCam, sceneMusic, nullptr);
    fbb.Finish(sceneDefOffset);

    entt::registry registry;
    loadScene(registry, Scenes::GetMutableSceneDef(fbb.GetBufferPointer()));

    ASSERT_TRUE(registry.ctx().contains<const Types::View3DConfig*>());
    ASSERT_TRUE(registry.ctx().contains<const Types::EnvironmentConfig*>());
    ASSERT_TRUE(registry.ctx().contains<const Types::CameraConfig*>());
    ASSERT_TRUE(registry.ctx().contains<const Types::MusicConfig*>());
    EXPECT_EQ(registry.ctx().get<const Types::CameraConfig*>()->mode(), Types::CameraMode_CCTV);
    EXPECT_STREQ(registry.ctx().get<const Types::EnvironmentConfig*>()->name()->c_str(), "dorm");
    EXPECT_STREQ(registry.ctx().get<const Types::MusicConfig*>()->filename()->c_str(), "bgm_test");

    auto view = registry.view<const Types::ModelConfig*,
                              const Types::MovementConfig*,
                              const Types::TextConfig*,
                              const Types::SpriteConfig*>();
    int count = 0;
    for (auto [e, model, move, text, sprite] : view.each())
    {
        (void)e;
        ++count;
        EXPECT_STREQ(model->mesh_file_path()->c_str(), "models/hero.mdl3");
        EXPECT_EQ(move->tile_size(), 4096);
        EXPECT_EQ(text->font_size(), 12);
        EXPECT_EQ(sprite->sprite_type(), 1);
    }
    EXPECT_EQ(count, 1);

    unloadScene(registry);
    EXPECT_FALSE(registry.ctx().contains<const Types::View3DConfig*>());
    EXPECT_FALSE(registry.ctx().contains<const Types::CameraConfig*>());
}

TEST(MigrationSmokeTest, CompiledScenesJsonBinaryParsesBlocksDSEnums)
{
    entt::registry registry;
    loadScene(registry, "../../autogenerated/flatbuffers/data/scenes.bin");

    ASSERT_TRUE(registry.ctx().contains<const Scenes::GraphicsData*>());
    const auto* gfx = registry.ctx().get<const Scenes::GraphicsData*>();
    ASSERT_NE(gfx, nullptr);

    EXPECT_EQ(gfx->video_set_mode(), Nds::VideoMode_MODE_0_3D);
    EXPECT_EQ(gfx->video_display_flags(), Nds::DisplayFlags_BG0_ACTIVE | Nds::DisplayFlags_BG3_ACTIVE);
    EXPECT_EQ(gfx->video_set_mode_sub(), Nds::VideoMode_MODE_0_2D);
    EXPECT_EQ(gfx->video_display_flags_sub(), Nds::DisplayFlags_BG0_ACTIVE);
    EXPECT_EQ(gfx->vram_set_bank_a(), Nds::VramBankA_TEXTURE);
    EXPECT_EQ(gfx->vram_set_bank_b(), Nds::VramBankB_MAIN_BG);
    EXPECT_EQ(gfx->vram_set_bank_c(), Nds::VramBankC_SUB_BG);
    EXPECT_EQ(gfx->vram_set_bank_d(), Nds::VramBankD_SUB_SPRITE);
    EXPECT_EQ(gfx->vram_set_bank_e(), Nds::VramBankE_None);

    ASSERT_NE(gfx->bg_init(), nullptr);
    ASSERT_EQ(gfx->bg_init()->size(), 1u);
    EXPECT_EQ(gfx->bg_init()->Get(0)->type(), Nds::BgType_Bmp8);
    EXPECT_EQ(gfx->bg_init()->Get(0)->size(), Nds::BgSize_B8_256x256);

    ASSERT_TRUE(registry.ctx().contains<const Types::CameraConfig*>());
    EXPECT_EQ(registry.ctx().get<const Types::CameraConfig*>()->mode(), Types::CameraMode_Follow);

    unloadScene(registry);
}
