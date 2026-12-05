/**
 * @file    systems.hpp
 * @brief   Aegis Engine 2 core ECS systems (Nintendo DS / BlocksDS)
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include <entt/entt.hpp>

/**
 * @brief Runtime toggles for 3D scene rendering in sceneSystem.
 */
struct SceneRenderSettings
{
    bool enableBillboards = true;
    bool enableCharacterAnim = true;
};

/**
 * @brief Access mutable 3D render settings stored in registry context.
 */
SceneRenderSettings& getSceneRenderSettings(entt::registry& registry);

/**
 * @brief Example system
 * @param registry EnTT registry
 */
void exampleSystem(entt::registry& registry);

/**
 * @brief Renders graphics (legacy demo system)
 * @param registry EnTT registry
 */
void renderSystem(entt::registry& registry);

/**
 * @brief Polls inputs
 * @param registry EnTT registry
 */
void inputSystem(entt::registry& registry);

/**
 * @brief Data-driven Aegis Engine 2 scene lifecycle, 2D timeline/effects, video,
 *        input transitions, 3D environment/character rendering, and tile triggers.
 */
void sceneSystem(entt::registry& registry);

/**
 * @brief Unload active scene and reset all NDS 2D/3D/audio/VRAM hardware state.
 */
void shutdownSceneHardware(entt::registry& registry);
