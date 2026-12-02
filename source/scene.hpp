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
 *
 * Unloads the current scene first. Components are stored as pointers into the
 * scene buffer, so the caller owns the buffer and it must outlive the loaded scene.
 * Does nothing if @p sceneDef is null.
 *
 * @param registry  Registry to populate.
 * @param sceneDef  Writable FlatBuffers scene root. Not verified by this function.
 */
void loadScene(entt::registry& registry, Scenes::SceneDef* sceneDef);

/**
 * @brief Load a scene from a file and retain its FlatBuffers buffer in the registry.
 *
 * The file is fully read into a single exact-size buffer. In debug builds
 * (NDEBUG not defined) the buffer is verified with the FlatBuffers Verifier;
 * release builds skip verification because scene binaries are generated at build time.
 *
 * On any failure (empty or too-long path, file not found, short read, failed
 * verification) the function returns without changing the currently loaded scene.
 * On success the old scene is unloaded and the new buffer is owned by the registry
 * until unloadScene() is called.
 *
 * @note Peak memory briefly holds both the old and new scene buffers.
 *
 * @param registry    Registry to populate.
 * @param binaryPath  Path to the scene .bin file (maximum 255 characters).
 */
void loadScene(entt::registry& registry, etl::string_view binaryPath);

/**
 * @brief Unload the current scene from ECS.
 *
 * Destroys all scene entities, clears the SceneData/GraphicsData context
 * pointers, and frees the file-backed scene buffer if one was loaded.
 * Safe to call when no scene is loaded.
 *
 * @param registry  Registry to clear.
 */
void unloadScene(entt::registry& registry);
