/**
 * @file SceneRuntimeTest.cpp
 * @brief Host unit tests for extended Aegis Engine 2 Scenes::SceneDef schema, transitions, and event queue.
 */

#include "Scene.hpp"
#include "scenes_generated.h"
#include "types/Types.hpp"

#include <entt/entt.hpp>
#include <flatbuffers/flatbuffers.h>
#include <gtest/gtest.h>

namespace
{
bool g_modalFlag = false;
bool testModalCheck(const entt::registry&)
{
    return g_modalFlag;
}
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
    const auto step1 = Scenes::CreateTimelineStepDirect(fbb,
                                                        Scenes::TimelineStepKind_Transition,
                                                        Nds::ScreenTarget_Both,
                                                        false,
                                                        0,
                                                        0,
                                                        0,
                                                        0,
                                                        static_cast<Nds::BlendFlags>(0),
                                                        false,
                                                        false,
                                                        false,
                                                        -1,
                                                        false,
                                                        0,
                                                        0,
                                                        0,
                                                        0,
                                                        6,
                                                        false,
                                                        static_cast<Nds::KeyFlags>(0),
                                                        0,
                                                        0,
                                                        Types::TextColor_White,
                                                        false,
                                                        nullptr,
                                                        "scenes/main_menu.bin");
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
                                                   nullptr,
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
    loadedVelocity->mutate_dx(ae::q20_12_t(7).raw_value());
    EXPECT_EQ(loadedVelocity->dx(), ae::q20_12_t(7).raw_value());
    EXPECT_EQ(sceneEntity->velocity()->dx(), ae::q20_12_t(7).raw_value());
    EXPECT_EQ(registry.ctx().get<const Scenes::SceneData*>(), scene->scene_data());

    unloadScene(registry);
}
