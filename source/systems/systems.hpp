/**
 * @file    systems.hpp
 * @brief   Aegis Engine 2 core ECS systems (Nintendo DS / BlocksDS).
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <entt/entt.hpp>

/**
 * @brief Runtime toggles for 3D scene rendering in sceneSystem.
 */
struct SceneRenderSettings
{
    bool enableBillboards = true;    ///< Whether to draw 3D environment billboards.
    bool enableCharacterAnim = true; ///< Whether to drive walk/idle character animations.
};

/**
 * @brief Access mutable 3D render settings stored in the registry context.
 * @param registry Active EnTT registry.
 * @return Reference to the SceneRenderSettings singleton in registry context.
 */
SceneRenderSettings& getSceneRenderSettings(entt::registry& registry);

/**
 * @brief Runs the data-driven scene lifecycle, 2D timelines/effects, video, input, 3D rendering, and tile triggers.
 * @param registry Active EnTT registry.
 */
void sceneSystem(entt::registry& registry);

/**
 * @brief Unloads the active scene and resets all NDS 2D, 3D, audio, and VRAM hardware state.
 * @param registry Active EnTT registry.
 */
void shutdownSceneHardware(entt::registry& registry);
