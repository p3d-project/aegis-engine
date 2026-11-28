#include <gtest/gtest.h>

#include <entt/entt.hpp>
#include <etl/vector.h>
#include <flatbuffers/flatbuffers.h>

#include "types.hpp"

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

TEST(FixedPointTest, DeltaTimeIsPositive)
{
    const ae::q20_12_t dt = ae::q20_12_t(1) / 60;

    EXPECT_GT(dt, ae::q20_12_t(0));
}
