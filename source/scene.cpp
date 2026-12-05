/**
 * @file    scene.cpp
 * @brief   Aegis Engine 2 data-driven FlatBuffers scene loader & event queue
 * @author  Taha Rashid (TheBossT910 / thebosst)
 **/

#include "scene.hpp"
#include "components_generated.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

namespace
{
struct SceneBuffer
{
    std::vector<std::uint8_t> bytes;
};

struct SceneEntityTag
{
};

struct SceneFlowState
{
    std::string pendingSceneRelPath;
    std::int32_t pendingFadeOutRaw = 0;
    etl::vector<SceneEvent, 8> events;
    SceneModalPredicate modalPredicate = nullptr;
};

SceneFlowState& getOrCreateFlowState(entt::registry& registry)
{
    if (auto* st = registry.ctx().find<SceneFlowState>())
    {
        return *st;
    }
    return registry.ctx().emplace<SceneFlowState>();
}

// Reads a whole file into 'out' with a single exact-size allocation.
bool readFile(etl::string_view path, std::vector<std::uint8_t>& out)
{
    char cPath[256];
    if (path.empty() || path.size() >= sizeof(cPath))
    {
        return false;
    }
    std::memcpy(cPath, path.data(), path.size());
    cPath[path.size()] = '\0';

    std::FILE* file = std::fopen(cPath, "rb");
    if (nullptr == file)
    {
        return false;
    }

    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::rewind(file);

    bool ok = false;
    if (size > 0)
    {
        out.resize(static_cast<std::size_t>(size));
        ok = std::fread(out.data(), 1u, out.size(), file) == out.size();
    }
    std::fclose(file);
    return ok;
}

void populateScene(entt::registry& registry, Scenes::SceneDef* sceneDef)
{
    registry.ctx().emplace<const Scenes::SceneDef*>(sceneDef);

    if (const auto* sceneData = sceneDef->scene_data())
    {
        registry.ctx().emplace<const Scenes::SceneData*>(sceneData);
    }
    if (const auto* graphicsData = sceneDef->graphics_data())
    {
        registry.ctx().emplace<const Scenes::GraphicsData*>(graphicsData);
    }
    if (const auto* view3d = sceneDef->view_3d_config())
    {
        registry.ctx().emplace<const Types::View3DConfig*>(view3d);
    }
    if (const auto* env = sceneDef->environment())
    {
        registry.ctx().emplace<const Types::EnvironmentConfig*>(env);
    }
    if (const auto* cam = sceneDef->camera())
    {
        registry.ctx().emplace<const Types::CameraConfig*>(cam);
    }
    if (const auto* music = sceneDef->music())
    {
        registry.ctx().emplace<const Types::MusicConfig*>(music);
    }
    if (const auto* uiScreens = sceneDef->ui_screens())
    {
        registry.ctx().emplace<const flatbuffers::Vector<flatbuffers::Offset<Types::UIScreenDef>>*>(uiScreens);
    }
    if (const auto* video = sceneDef->video())
    {
        registry.ctx().emplace<const Scenes::VideoSceneDef*>(video);
    }

    // add entities
    if (auto* entities = sceneDef->mutable_entities())
    {
        // Pre-size the pools once
        registry.storage<entt::entity>().reserve(registry.storage<entt::entity>().size() + entities->size());
        registry.storage<SceneEntityTag>().reserve(entities->size());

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
            if (const auto* camera = sceneEntity->camera())
            {
                registry.emplace<const Types::CameraConfig*>(entity, camera);
            }
            if (const auto* movement = sceneEntity->movement())
            {
                registry.emplace<const Types::MovementConfig*>(entity, movement);
            }
            if (const auto* model = sceneEntity->model())
            {
                registry.emplace<const Types::ModelConfig*>(entity, model);
            }
            if (const auto* animation = sceneEntity->animation())
            {
                registry.emplace<const Types::AnimationConfig*>(entity, animation);
            }
            if (const auto* sprite = sceneEntity->sprite())
            {
                registry.emplace<const Types::SpriteConfig*>(entity, sprite);
            }
            if (const auto* text = sceneEntity->text())
            {
                registry.emplace<const Types::TextConfig*>(entity, text);
            }
            if (const auto* music = sceneEntity->music())
            {
                registry.emplace<const Types::MusicConfig*>(entity, music);
            }
            if (const auto* sfx = sceneEntity->sfx())
            {
                registry.emplace<const Types::SFXConfig*>(entity, sfx);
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

bool loadScene(entt::registry& registry, etl::string_view binaryPath)
{
    // Load and verify before unloading, so a bad file leaves the current scene intact.
    // Old and new buffers briefly coexist.
    std::vector<std::uint8_t> buffer;
    if (!readFile(binaryPath, buffer))
    {
        return false;
    }

#ifndef NDEBUG
    // Scene .bin files are generated by flatc at build time, so they're trusted in release.
    // Debug builds (and host tests) still verify to catch bad data early.
    flatbuffers::Verifier verifier(buffer.data(), buffer.size());
    if (!Scenes::VerifySceneDefBuffer(verifier))
    {
        return false;
    }
#endif

    unloadScene(registry);
    auto& sceneBuffer = registry.ctx().emplace<SceneBuffer>(SceneBuffer{std::move(buffer)});
    populateScene(registry, Scenes::GetMutableSceneDef(sceneBuffer.bytes.data()));
    return true;
}

void unloadScene(entt::registry& registry)
{
    auto view = registry.view<SceneEntityTag>();
    registry.destroy(view.begin(), view.end());
    registry.ctx().erase<const Scenes::SceneDef*>();
    registry.ctx().erase<const Scenes::SceneData*>();
    registry.ctx().erase<const Scenes::GraphicsData*>();
    registry.ctx().erase<const Types::View3DConfig*>();
    registry.ctx().erase<const Types::EnvironmentConfig*>();
    registry.ctx().erase<const Types::CameraConfig*>();
    registry.ctx().erase<const Types::MusicConfig*>();
    registry.ctx().erase<const flatbuffers::Vector<flatbuffers::Offset<Types::UIScreenDef>>*>();
    registry.ctx().erase<const Scenes::VideoSceneDef*>();
    registry.ctx().erase<SceneBuffer>();
}

void requestSceneTransition(entt::registry& registry, etl::string_view sceneRelPath, std::int32_t fadeOutRaw)
{
    auto& flow = getOrCreateFlowState(registry);
    flow.pendingSceneRelPath.assign(sceneRelPath.data(), sceneRelPath.size());
    flow.pendingFadeOutRaw = fadeOutRaw;
}

bool consumePendingSceneTransition(entt::registry& registry, std::string& outPath, std::int32_t* outFadeRaw)
{
    auto* flow = registry.ctx().find<SceneFlowState>();
    if (!flow || flow->pendingSceneRelPath.empty())
    {
        return false;
    }
    outPath = std::move(flow->pendingSceneRelPath);
    flow->pendingSceneRelPath.clear();
    if (outFadeRaw != nullptr)
    {
        *outFadeRaw = flow->pendingFadeOutRaw;
    }
    flow->pendingFadeOutRaw = 0;
    return true;
}

const Scenes::SceneDef* getActiveSceneDef(const entt::registry& registry)
{
    if (const auto* const* ptr = registry.ctx().find<const Scenes::SceneDef*>())
    {
        return *ptr;
    }
    return nullptr;
}

void pushSceneEvent(entt::registry& registry, std::string eventId, std::string target)
{
    auto& flow = getOrCreateFlowState(registry);
    if (!flow.events.full())
    {
        flow.events.push_back(SceneEvent{std::move(eventId), std::move(target)});
    }
}

etl::vector<SceneEvent, 8> pollSceneEvents(entt::registry& registry)
{
    etl::vector<SceneEvent, 8> out;
    if (auto* flow = registry.ctx().find<SceneFlowState>())
    {
        out = std::move(flow->events);
        flow->events.clear();
    }
    return out;
}

void setSceneModalPredicate(entt::registry& registry, SceneModalPredicate predicate)
{
    getOrCreateFlowState(registry).modalPredicate = predicate;
}

bool isSceneModalBlocked(const entt::registry& registry)
{
    if (const auto* flow = registry.ctx().find<SceneFlowState>(); flow && flow->modalPredicate != nullptr)
    {
        return flow->modalPredicate(registry);
    }
    return false;
}
