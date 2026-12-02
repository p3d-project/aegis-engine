#include <gtest/gtest.h>

#include <entt/entt.hpp>
#include <etl/vector.h>
#include <flatbuffers/flatbuffers.h>
#include <vector>

#include "components_generated.h"
#include "scene.hpp"
#include "types/types.hpp"

TEST(EnTTSubmoduleTest, RegistryStoresComponent)
{
    struct Position
    {
        int x;
        int y;
    };

    entt::registry registry;
    const auto entity = registry.create();
    registry.emplace<Position>(entity, 3, 4);

    const auto& position = registry.get<Position>(entity);
    EXPECT_EQ(position.x, 3);
    EXPECT_EQ(position.y, 4);
}

TEST(ETLSubmoduleTest, FixedCapacityVectorStoresValues)
{
    etl::vector<int, 4> values;
    values.push_back(7);

    ASSERT_EQ(values.size(), 1);
    EXPECT_EQ(values[0], 7);
}

TEST(FlatBuffersSubmoduleTest, BuilderStoresString)
{
    flatbuffers::FlatBufferBuilder builder;
    const auto message = builder.CreateString("hello");
    builder.Finish(message);

    const auto* result = flatbuffers::GetRoot<flatbuffers::String>(builder.GetBufferPointer());
    EXPECT_EQ(result->str(), "hello");
}

TEST(SceneLoadTest, EnTTMutatesFlatBufferComponentsInPlace)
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
    loadedVelocity->mutate_dx(7.0F);
    EXPECT_FLOAT_EQ(loadedVelocity->dx(), 7.0F);
    EXPECT_FLOAT_EQ(sceneEntity->velocity()->dx(), 7.0F);
    EXPECT_EQ(registry.ctx().get<const Scenes::SceneData*>(), scene->scene_data());

    unloadScene(registry);
}

TEST(FixedPointTest, DeltaTimeIsPositive)
{
    const ae::q20_12_t dt = ae::q20_12_t(1) / 60;

    EXPECT_GT(dt, ae::q20_12_t(0));
}
