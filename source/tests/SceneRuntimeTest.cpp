/**
 * @file SceneRuntimeTest.cpp
 * @brief Host unit tests for extended Aegis Engine 2 Scenes::SceneDef schema, transitions, and event queue.
 */

#include "Engine.hpp"
#include "Scene.hpp"
#include "components_generated.h"
#include "scenes_generated.h"
#include "types/Types.hpp"
#include "ui/UI.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <entt/entt.hpp>
#include <filesystem>
#include <flatbuffers/flatbuffers.h>
#include <gtest/gtest.h>
#include <random>
#include <string>
#include <vector>

namespace
{
bool g_modalFlag = false;
bool testModalCheck(const entt::registry&)
{
    return g_modalFlag;
}

class ScopedTempFile
{
  public:
    explicit ScopedTempFile(const std::string& prefix)
    {
        static std::atomic<std::uint64_t> counter{0};
        const auto id = counter.fetch_add(1, std::memory_order_relaxed);
        const auto stamp = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        const auto randVal = static_cast<std::uint64_t>(std::random_device{}());
        const std::filesystem::path dir = std::filesystem::temp_directory_path();
        path_ = (dir / (prefix + "_" + std::to_string(stamp) + "_" + std::to_string(randVal) + "_" +
                        std::to_string(id) + ".bin"))
                    .string();
    }

    ~ScopedTempFile()
    {
        if (!path_.empty())
        {
            std::error_code ec;
            std::filesystem::remove(path_, ec);
        }
    }

    ScopedTempFile(const ScopedTempFile&) = delete;
    ScopedTempFile& operator=(const ScopedTempFile&) = delete;

    bool writeBytes(const void* data, std::size_t size) const
    {
        std::FILE* f = std::fopen(path_.c_str(), "wb");
        if (f == nullptr)
        {
            return false;
        }
        const bool ok = (size == 0) || (std::fwrite(data, 1u, size, f) == size);
        std::fclose(f);
        return ok;
    }

    const std::string& path() const
    {
        return path_;
    }

  private:
    std::string path_;
};

struct PersistentTag
{
    int id = 0;
};
} // namespace

TEST(SceneRuntimeTest, ExtendedSceneDefTimelineTriggersAndBindingsRoundTrip)
{
    flatbuffers::FlatBufferBuilder fbb;

    const auto sceneData = Scenes::CreateSceneDataDirect(fbb, "IntroScene");

    const auto bg0 =
        Scenes::CreateBgInitConfigDirect(fbb,
                                         0,
                                         Nds::BgType_Text8bpp,
                                         Nds::BgSize_T_512x512,
                                         11,
                                         2,
                                         "graphics/IntroView/backgrounds/silhouetteBackground/silhouetteBackground",
                                         0,
                                         8192,
                                         false,
                                         false,
                                         0,
                                         0,
                                         true,
                                         256,
                                         -192);
    std::vector<flatbuffers::Offset<Scenes::BgInitConfig>> mainBgs{bg0};

    const auto initBlend = static_cast<Nds::BlendFlags>(Nds::BlendFlags_BLEND_ALPHA | Nds::BlendFlags_BG2_SRC |
                                                        Nds::BlendFlags_BACKDROP_DST);
    const auto gfx = Scenes::CreateGraphicsDataDirect(fbb,
                                                      Nds::VideoMode_MODE_3_2D,
                                                      static_cast<Nds::DisplayFlags>(0),
                                                      Nds::VideoMode_MODE_3_2D,
                                                      static_cast<Nds::DisplayFlags>(0),
                                                      Nds::VramBankA_MAIN_BG,
                                                      Nds::VramBankB_MAIN_SPRITE,
                                                      Nds::VramBankC_SUB_BG,
                                                      Nds::VramBankD_MAIN_BG_0x06020000,
                                                      Nds::VramBankE_BG_EXT_PALETTE,
                                                      Nds::VramBankF_None,
                                                      Nds::VramBankG_None,
                                                      Nds::VramBankH_SUB_BG_EXT_PALETTE,
                                                      Nds::VramBankI_None,
                                                      true,
                                                      true,
                                                      nullptr,
                                                      &mainBgs,
                                                      nullptr,
                                                      nullptr,
                                                      Nds::OamMapping_Mapping_1D_128,
                                                      false,
                                                      Nds::OamMapping_None,
                                                      false,
                                                      initBlend,
                                                      0,
                                                      16);

    const auto step0 = Scenes::CreateTimelineStep(
        fbb, Scenes::TimelineStepKind_BrightnessFade, Nds::ScreenTarget_Main, false, -16, 0, 4506);
    const auto nextSceneStr = fbb.CreateString("scenes/main_menu.bin");
    Scenes::TimelineStepBuilder step1Builder(fbb);
    step1Builder.add_kind(Scenes::TimelineStepKind_Transition);
    step1Builder.add_next_scene(nextSceneStr);
    const auto step1 = step1Builder.Finish();
    std::vector<flatbuffers::Offset<Scenes::TimelineStep>> steps{step0, step1};

    const auto fxBlend =
        static_cast<Nds::BlendFlags>(Nds::BlendFlags_BLEND_ALPHA | Nds::BlendFlags_BG3_SRC | Nds::BlendFlags_BG2_DST);
    const auto fx0 =
        Scenes::CreateSceneEffect(fbb, Scenes::SceneEffectKind_BgSineRotation, false, fxBlend, 0, 6, 4, 3, true);
    std::vector<flatbuffers::Offset<Scenes::SceneEffect>> effects{fx0};

    const auto trKeys =
        static_cast<Nds::KeyFlags>(Nds::KeyFlags_KEY_A | Nds::KeyFlags_KEY_START | Nds::KeyFlags_KEY_TOUCH);
    const auto inputTr =
        Scenes::CreateInputTransitionDefDirect(fbb, trKeys, 2, true, 3482, "scenes/main_menu.bin", nullptr, true, 2);
    std::vector<flatbuffers::Offset<Scenes::InputTransitionDef>> inputTrs{inputTr};

    const auto tileTr = Scenes::CreateTileTriggerDefDirect(fbb,
                                                           603,
                                                           true,
                                                           Nds::KeyFlags_KEY_A,
                                                           "menu_hud",
                                                           "hud_location",
                                                           "Talk",
                                                           nullptr,
                                                           "dialogue",
                                                           "dialogue/demo_dialogue.bin");
    std::vector<flatbuffers::Offset<Scenes::TileTriggerDef>> tileTrs{tileTr};

    const auto uiBind = Scenes::CreateUIScreenBindingDirect(fbb, "menu_hud", "ui/menu_hud.bin", true);
    std::vector<flatbuffers::Offset<Scenes::UIScreenBinding>> uiBinds{uiBind};

    const auto root = Scenes::CreateSceneDefDirect(fbb,
                                                   7,
                                                   sceneData,
                                                   gfx,
                                                   nullptr,
                                                   0,
                                                   0,
                                                   0,
                                                   0,
                                                   "environments/dorm/dorm.meta.bin",
                                                   0,
                                                   nullptr,
                                                   &uiBinds,
                                                   nullptr,
                                                   &steps,
                                                   &effects,
                                                   &inputTrs,
                                                   &tileTrs);
    fbb.Finish(root);

    entt::registry registry;
    loadScene(registry, Scenes::GetMutableSceneDef(fbb.GetBufferPointer()));

    const auto* loaded = getActiveSceneDef(registry);
    ASSERT_NE(loaded, nullptr);
    EXPECT_EQ(loaded->id(), 7);
    EXPECT_STREQ(loaded->environment_path()->c_str(), "environments/dorm/dorm.meta.bin");
    ASSERT_EQ(loaded->timeline()->size(), 2u);
    EXPECT_EQ(loaded->timeline()->Get(0)->duration_raw(), 4506);
    EXPECT_STREQ(loaded->timeline()->Get(1)->next_scene()->c_str(), "scenes/main_menu.bin");
    ASSERT_EQ(loaded->effects()->size(), 1u);
    EXPECT_EQ(loaded->effects()->Get(0)->max_eva(), 6);
    ASSERT_EQ(loaded->input_transitions()->size(), 1u);
    EXPECT_EQ(loaded->input_transitions()->Get(0)->active_from_step(), 2);
    ASSERT_EQ(loaded->tile_triggers()->size(), 1u);
    EXPECT_EQ(loaded->tile_triggers()->Get(0)->tile_id(), 603);
    EXPECT_STREQ(loaded->tile_triggers()->Get(0)->event_id()->c_str(), "dialogue");

    unloadScene(registry);
    EXPECT_EQ(getActiveSceneDef(registry), nullptr);
}

TEST(SceneRuntimeTest, TransitionQueueEventsAndModalPredicate)
{
    entt::registry registry;

    std::string outPath;
    std::int32_t outFade = -1;
    EXPECT_FALSE(consumePendingSceneTransition(registry, outPath, &outFade));

    requestSceneTransition(registry, "scenes/iwatodai_dorm.bin", 2458);
    EXPECT_TRUE(consumePendingSceneTransition(registry, outPath, &outFade));
    EXPECT_EQ(outPath, "scenes/iwatodai_dorm.bin");
    EXPECT_EQ(outFade, 2458);
    EXPECT_FALSE(consumePendingSceneTransition(registry, outPath, &outFade));

    pushSceneEvent(registry, "dialogue", "dialogue/demo_dialogue.bin");
    pushSceneEvent(registry, "open_pause");
    auto events = pollSceneEvents(registry);
    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].eventId, "dialogue");
    EXPECT_EQ(events[0].target, "dialogue/demo_dialogue.bin");
    EXPECT_EQ(events[1].eventId, "open_pause");
    EXPECT_TRUE(pollSceneEvents(registry).empty());

    EXPECT_FALSE(isSceneModalBlocked(registry));
    setSceneModalPredicate(registry, &testModalCheck);
    g_modalFlag = true;
    EXPECT_TRUE(isSceneModalBlocked(registry));
    g_modalFlag = false;
    EXPECT_FALSE(isSceneModalBlocked(registry));
}

TEST(SceneRuntimeTest, FlatBuffersScenePopulatesTypedEntitiesAndContext)
{
    flatbuffers::FlatBufferBuilder fbb;

    const auto sceneData = Scenes::CreateSceneDataDirect(fbb, "FlatBuffers Smoke Scene");
    const auto view3d = Types::CreateView3DConfig(fbb);
    const auto env = Types::CreateEnvironmentConfigDirect(fbb, "dorm", "dorm.bin");
    const auto sceneCam = Types::CreateCameraConfig(fbb, Types::CameraMode_CCTV);
    const auto sceneMusic = Types::CreateMusicConfigDirect(fbb, "bgm_test", 0, -4096);

    const auto entityMove = Types::CreateMovementConfig(fbb);
    const auto entityText = Types::CreateTextConfigDirect(fbb, "fonts/default", 12);
    const auto entitySprite = Types::CreateSpriteConfigDirect(fbb, "graphics/portrait", 1, 2);

    const auto entity = Scenes::CreateEntityDirect(
        fbb, "Hero", nullptr, nullptr, nullptr, 0, entityMove, 0, entitySprite, entityText, 0);

    std::vector<flatbuffers::Offset<Scenes::Entity>> entities{entity};
    const auto sceneDefOffset =
        Scenes::CreateSceneDefDirect(fbb, 42, sceneData, 0, &entities, view3d, env, sceneCam, sceneMusic);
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

    auto view = registry.view<const Types::MovementConfig*, const Types::TextConfig*, const Types::SpriteConfig*>();
    int count = 0;
    for (auto [e, move, text, sprite] : view.each())
    {
        (void)e;
        ++count;
        EXPECT_EQ(move->tile_size(), 4096);
        EXPECT_EQ(text->font_size(), 12);
        EXPECT_STREQ(sprite->asset_path()->c_str(), "graphics/portrait");
        EXPECT_EQ(sprite->x(), 1);
        EXPECT_EQ(sprite->y(), 2);
    }
    EXPECT_EQ(count, 1);

    unloadScene(registry);
    EXPECT_FALSE(registry.ctx().contains<const Types::View3DConfig*>());
    EXPECT_FALSE(registry.ctx().contains<const Types::CameraConfig*>());
}

TEST(SceneRuntimeTest, CompiledScenesJsonBinaryParsesBlocksDSEnums)
{
    entt::registry registry;
    ASSERT_TRUE(loadScene(registry, AE_SCENES_BIN_PATH));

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

TEST(SceneRuntimeTest, EnTTMutatesFlatBufferComponentsInPlace)
{
    flatbuffers::FlatBufferBuilder builder;
    const Components::Position position{ae::q20_12_t(3).raw_value(), ae::q20_12_t(4).raw_value()};
    const Components::Velocity velocity{ae::q20_12_t(1).raw_value(), ae::q20_12_t(2).raw_value()};
    const Components::Input input{1};
    const auto sceneData = Scenes::CreateSceneDataDirect(builder, "test");
    const auto entity = Scenes::CreateEntity(builder, 0, &position, &velocity, &input);
    const auto entities = builder.CreateVector(std::vector{entity});
    const auto sceneOffset = Scenes::CreateSceneDef(builder, 0, sceneData, 0, entities);
    Scenes::FinishSceneDefBuffer(builder, sceneOffset);

    auto* scene = Scenes::GetMutableSceneDef(builder.GetBufferPointer());
    const auto* sceneEntity = scene->entities()->Get(0);
    entt::registry registry;
    loadScene(registry, scene);

    const auto positionView = registry.view<Components::Position*>();
    ASSERT_EQ(positionView.size(), 1U);
    const auto loadedEntity = *positionView.begin();
    auto* loadedPosition = registry.get<Components::Position*>(loadedEntity);
    auto* loadedVelocity = registry.get<Components::Velocity*>(loadedEntity);
    auto* loadedInput = registry.get<Components::Input*>(loadedEntity);
    EXPECT_EQ(loadedPosition, sceneEntity->position());
    EXPECT_EQ(loadedVelocity, sceneEntity->velocity());
    EXPECT_EQ(loadedInput, sceneEntity->input());

    const std::int32_t updatedDx = ae::q20_12_t(7).raw_value();
    loadedVelocity->mutate_dx(updatedDx);
    EXPECT_EQ(loadedVelocity->dx(), updatedDx);
    EXPECT_EQ(sceneEntity->velocity()->dx(), updatedDx);
    EXPECT_EQ(registry.ctx().get<const Scenes::SceneData*>(), scene->scene_data());

    unloadScene(registry);
}

TEST(SceneRuntimeTest, LoadSceneFailurePreservesActiveScene)
{
    flatbuffers::FlatBufferBuilder fbb;
    const Components::Position position{ae::q20_12_t(5).raw_value(), ae::q20_12_t(6).raw_value()};
    const auto sceneData = Scenes::CreateSceneDataDirect(fbb, "ActiveScene");
    const auto entity = Scenes::CreateEntity(fbb, 0, &position);
    const auto entities = fbb.CreateVector(std::vector{entity});
    const auto sceneOffset = Scenes::CreateSceneDef(fbb, 99, sceneData, 0, entities);
    Scenes::FinishSceneDefBuffer(fbb, sceneOffset);

    entt::registry registry;
    loadScene(registry, Scenes::GetMutableSceneDef(fbb.GetBufferPointer()));

    const auto* activeBefore = getActiveSceneDef(registry);
    ASSERT_NE(activeBefore, nullptr);
    EXPECT_EQ(activeBefore->id(), 99);
    ASSERT_EQ(registry.view<Components::Position*>().size(), 1U);
    const entt::entity existingEntity = *registry.view<Components::Position*>().begin();

    // Missing file
    ScopedTempFile missingFile("aegis_missing_scene");
    EXPECT_FALSE(loadScene(registry, etl::string_view(missingFile.path().data(), missingFile.path().size())));
    EXPECT_EQ(getActiveSceneDef(registry), activeBefore);
    EXPECT_EQ(registry.view<Components::Position*>().size(), 1U);
    EXPECT_TRUE(registry.valid(existingEntity));

    // Corrupt bytes
    ScopedTempFile corruptFile("aegis_corrupt_scene");
    const std::uint8_t corruptBytes[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xDE, 0xAD, 0xBE, 0xEF};
    ASSERT_TRUE(corruptFile.writeBytes(corruptBytes, sizeof(corruptBytes)));
    EXPECT_FALSE(loadScene(registry, etl::string_view(corruptFile.path().data(), corruptFile.path().size())));
    EXPECT_EQ(getActiveSceneDef(registry), activeBefore);
    EXPECT_EQ(getActiveSceneDef(registry)->id(), 99);
    EXPECT_EQ(registry.view<Components::Position*>().size(), 1U);
    EXPECT_TRUE(registry.valid(existingEntity));

    // Empty (0-byte) file
    ScopedTempFile emptyFile("aegis_empty_scene");
    ASSERT_TRUE(emptyFile.writeBytes(nullptr, 0));
    EXPECT_FALSE(loadScene(registry, etl::string_view(emptyFile.path().data(), emptyFile.path().size())));
    EXPECT_EQ(getActiveSceneDef(registry), activeBefore);
    EXPECT_EQ(registry.view<Components::Position*>().size(), 1U);
    EXPECT_TRUE(registry.valid(existingEntity));

    unloadScene(registry);
}

TEST(SceneRuntimeTest, UnloadSceneClearsQueuedEventsAndPreservesPersistentEntities)
{
    entt::registry registry;

    const entt::entity persistent = registry.create();
    registry.emplace<PersistentTag>(persistent, 123);

    flatbuffers::FlatBufferBuilder fbb;
    const Components::Position position{ae::q20_12_t(1).raw_value(), ae::q20_12_t(2).raw_value()};
    const auto sceneData = Scenes::CreateSceneDataDirect(fbb, "TransientScene");
    const auto entity = Scenes::CreateEntity(fbb, 0, &position);
    const auto entities = fbb.CreateVector(std::vector{entity});
    const auto sceneOffset = Scenes::CreateSceneDef(fbb, 10, sceneData, 0, entities);
    Scenes::FinishSceneDefBuffer(fbb, sceneOffset);

    loadScene(registry, Scenes::GetMutableSceneDef(fbb.GetBufferPointer()));
    ASSERT_EQ(registry.view<Components::Position*>().size(), 1U);
    const entt::entity sceneEntity = *registry.view<Components::Position*>().begin();

    pushSceneEvent(registry, "dialogue", "dialogue/demo.bin");
    pushSceneEvent(registry, "open_pause");

    unloadScene(registry);

    EXPECT_EQ(getActiveSceneDef(registry), nullptr);
    EXPECT_FALSE(registry.valid(sceneEntity));
    EXPECT_EQ(registry.view<Components::Position*>().size(), 0U);
    EXPECT_TRUE(pollSceneEvents(registry).empty());

    ASSERT_TRUE(registry.valid(persistent));
    EXPECT_EQ(registry.get<PersistentTag>(persistent).id, 123);
}

TEST(SceneRuntimeTest, EngineRaiiLifecycleRunsHooksInOrderAndTearsDownCleanly)
{
    std::vector<int> callOrder;
    const auto onUpdate = [&](entt::registry& reg, ae::q20_12_t dt)
    {
        EXPECT_GT(dt, ae::q20_12_t{0});
        EXPECT_TRUE(reg.ctx().contains<UIContext>());
        callOrder.push_back(1);
    };
    const auto onPostScene = [&](entt::registry&, ae::q20_12_t) { callOrder.push_back(2); };

    {
        aegis::Engine engine(0, nullptr, {.initAudio = false, .initCamera = false});
        ASSERT_TRUE(engine.isReady());
        EXPECT_FALSE(engine.dataBasePath().empty());
        EXPECT_TRUE(loadScene(engine.registry(), AE_SCENES_BIN_PATH));
        ASSERT_NE(getActiveSceneDef(engine.registry()), nullptr);

        aegis::FrameHooks hooks{};
        hooks.onUpdate = aegis::FrameHooks::Callback::create(onUpdate);
        hooks.onPostScene = aegis::FrameHooks::Callback::create(onPostScene);
        engine.stepFrame(hooks);

        EXPECT_EQ(callOrder, (std::vector<int>{1, 2}));
    } // ~Engine() automatically tears down UI screens and active scene without leaks or crashes
}
