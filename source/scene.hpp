/**
 * @file    scene.hpp
 * @brief   Defines scene functions
 * @author  Taha Rashid (TheBossT910 / thebosst)
**/

#pragma once
#include "scenes_generated.h"
#include <entt/entt.hpp>
#include <etl/string_view.h>

/**
 * @brief Load a mutable FlatBuffers scene into ECS.
 * The writable backing buffer must outlive the loaded scene.
 */
void loadScene(entt::registry& registry, Scenes::SceneDef* sceneDef);
/**
 * @brief Load a scene from a file and retain its FlatBuffers buffer in the registry.
 */
void loadScene(entt::registry& registry, etl::string_view binaryPath);

/**
 * @brief Unload scene from ECS
 */
void unloadScene(entt::registry& registry);
