/**
 * @file    scene.cpp
 * @brief   "Views" in old aegis engine
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#include "scene.hpp"
#include "components_generated.h"
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace
{
struct SceneBuffer
{
    // TODO: use etl::vector
    std::vector<std::uint8_t> bytes;
};

struct SceneEntityTag
{
};

void populateScene(entt::registry& registry, Scenes::SceneDef* sceneDef)
{
    if (const auto* sceneData = sceneDef->scene_data())
    {
        registry.ctx().emplace<const Scenes::SceneData*>(sceneData);
    }
    if (const auto* graphicsData = sceneDef->graphics_data())
    {
        registry.ctx().emplace<const Scenes::GraphicsData*>(graphicsData);
    }

    // add entities
    if (auto* entities = sceneDef->mutable_entities())
    {
        for (flatbuffers::uoffset_t index = 0; index < entities->size(); ++index)
        {
            auto* sceneEntity = entities->GetMutableObject(index);
            if (!sceneEntity)
            {
                continue;
            }

            const entt::entity entity = registry.create();
            registry.emplace<SceneEntityTag>(entity);

            // add components
            if (auto* position = sceneEntity->mutable_position())
            {
                registry.emplace<Components::Position*>(entity, position);
            }
            if (auto* velocity = sceneEntity->mutable_velocity())
            {
                registry.emplace<Components::Velocity*>(entity, velocity);
            }
            if (auto* input = sceneEntity->mutable_input())
            {
                registry.emplace<Components::Input*>(entity, input);
            }
        }
    }
}
} // namespace

void loadScene(entt::registry& registry, Scenes::SceneDef* sceneDef)
{
    if (nullptr == sceneDef)
    {
        return;
    }

    unloadScene(registry);
    populateScene(registry, sceneDef);
}

void loadScene(entt::registry& registry, etl::string_view binaryPath)
{
    std::ifstream file(std::string(binaryPath.data(), binaryPath.size()), std::ios::binary);
    // TODO: use etl::vector
    std::vector<std::uint8_t> buffer{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

    flatbuffers::Verifier verifier(buffer.data(), buffer.size());
    if (!file || !Scenes::VerifySceneDefBuffer(verifier))
    {
        return;
    }

    unloadScene(registry);
    auto& sceneBuffer = registry.ctx().emplace<SceneBuffer>(SceneBuffer{std::move(buffer)});
    populateScene(registry, Scenes::GetMutableSceneDef(sceneBuffer.bytes.data()));
}

void unloadScene(entt::registry& registry)
{
    auto view = registry.view<SceneEntityTag>();
    registry.destroy(view.begin(), view.end());
    registry.ctx().erase<const Scenes::SceneData*>();
    registry.ctx().erase<const Scenes::GraphicsData*>();
    registry.ctx().erase<SceneBuffer>();
}
