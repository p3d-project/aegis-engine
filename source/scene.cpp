/**
 * @file    scene.cpp
 * @brief   "Views" in old aegis engine
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#include "scene.hpp"
#include "components_generated.h"
#include "tags_generated.h"
#include <cstdint>
#include <fstream>
#include <iterator>
#include <vector>

void loadScene(entt::registry& registry, const Scenes::SceneDef* sceneDef)
{
    if (nullptr == sceneDef)
    {
        return;
    }

    unloadScene(registry);

    // set data
    if (const auto* sceneData = sceneDef->scene_data())
    {
        auto unpackedSceneData = std::make_unique<Scenes::SceneDataT>();
        sceneData->UnPackTo(unpackedSceneData.get());
        registry.ctx().emplace<Scenes::SceneDataT>(std::move(*unpackedSceneData));
    }
    if (const auto* graphicsData = sceneDef->graphics_data())
    {
        auto unpackedGraphicsData = std::make_unique<Scenes::GraphicsDataT>();
        graphicsData->UnPackTo(unpackedGraphicsData.get());
        registry.ctx().emplace<Scenes::GraphicsDataT>(std::move(*unpackedGraphicsData));
    }

    // add entities
    if (const auto* entities = sceneDef->entities())
    {
        for (const auto* sceneEntity : *entities)
        {
            if (!sceneEntity)
            {
                continue;
            }

            const entt::entity entity = registry.create();
            registry.emplace<Tags::SceneEntityTagT>(entity);

            // add components
            if (const auto* position = sceneEntity->position())
            {
                registry.emplace<Components::Position>(entity, *position);
            }
            if (const auto* velocity = sceneEntity->velocity())
            {
                registry.emplace<Components::Velocity>(entity, *velocity);
            }
            if (const auto* input = sceneEntity->input())
            {
                registry.emplace<Components::Input>(entity, *input);
            }
        }
    }
}

void loadScene(entt::registry& registry, etl::string_view binaryPath)
{
    std::ifstream file(std::string(binaryPath.data(), binaryPath.size()), std::ios::binary);
    // TODO: replace std::vector with etl::vector
    const std::vector<std::uint8_t> buffer{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

    flatbuffers::Verifier verifier(buffer.data(), buffer.size());
    if (!file || !Scenes::VerifySceneDefBuffer(verifier))
    {
        return;
    }

    loadScene(registry, Scenes::GetSceneDef(buffer.data()));
}

void unloadScene(entt::registry& registry)
{
    auto view = registry.view<Tags::SceneEntityTagT>();
    registry.destroy(view.begin(), view.end());
    registry.ctx().erase<Scenes::SceneDataT>();
    registry.ctx().erase<Scenes::GraphicsDataT>();
}
