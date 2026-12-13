/**
 * @file    Scene.hpp
 * @brief   Defines Aegis Engine 2 data-driven scene loading, transitions, and events
 * @author  Taha Rashid (TheBossT910 / thebosst)
 **/

#pragma once
#include "scenes_generated.h"
#include <cstdint>
#include <entt/entt.hpp>
#include <etl/string_view.h>
#include <etl/vector.h>
#include <string>
#include <vector>

/**
 * @brief Domain event emitted by data-driven scene triggers or input bindings.
 */
struct SceneEvent
{
    std::string eventId;
    std::string target;
};

/**
 * @brief Predicate used by sceneSystem to pause movement, input bindings, and tile triggers
 *        while a modal UI (dialogue, pause menu, battle, etc.) is active.
 */
using SceneModalPredicate = bool (*)(const entt::registry&);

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
 * @param registry    Registry to populate.
 * @param binaryPath  Full path to the scene .bin file (maximum 255 characters).
 * @return true if the scene loaded and verified successfully.
 */
bool loadScene(entt::registry& registry, etl::string_view binaryPath);

/**
 * @brief Load a scene from an already-read FlatBuffers byte buffer and transfer ownership to the registry.
 *
 * Used by background fade-out preloading so the scene .bin is read once on a worker thread
 * and committed on the main thread without re-reading from storage.
 *
 * @param registry  Registry to populate.
 * @param bytes     Raw FlatBuffers scene binary bytes (moved into the registry on success).
 * @return true if the buffer verified and loaded successfully.
 */
bool loadSceneFromBuffer(entt::registry& registry, std::vector<std::uint8_t>&& bytes);

/**
 * @brief Unload the current scene from ECS.
 *
 * Destroys all scene entities, clears scene context pointers, and frees the
 * file-backed scene buffer if one was loaded. Safe to call when no scene is loaded.
 *
 * @param registry  Registry to clear.
 */
void unloadScene(entt::registry& registry);

/**
 * @brief Queue a scene transition (relative to aegis::io::getBasePath(), e.g. "scenes/intro.bin").
 *
 * When @p fadeOutRaw > 0 (Q20.12 seconds), sceneSystem fades both screens to black before loading.
 *
 * @param registry      Registry storing scene flow state.
 * @param sceneRelPath  Scene binary path relative to aegis::io::getBasePath().
 * @param fadeOutRaw    Optional fade-out duration in Q20.12 seconds (0 for immediate transition).
 */
void requestSceneTransition(entt::registry& registry, etl::string_view sceneRelPath, std::int32_t fadeOutRaw = 0);

/**
 * @brief Consume and clear any pending relative scene path queued via requestSceneTransition().
 *
 * @param registry    Registry to inspect.
 * @param outPath     Receives the queued relative path when returning true.
 * @param outFadeRaw  Optional pointer receiving the requested fade-out duration (Q20.12 seconds).
 * @return true if a transition was pending.
 */
bool consumePendingSceneTransition(entt::registry& registry, std::string& outPath, std::int32_t* outFadeRaw = nullptr);

/**
 * @brief Returns the active Scenes::SceneDef root if a scene is currently loaded, else nullptr.
 *
 * @param registry  Registry to inspect.
 * @return Pointer to the active Scenes::SceneDef, or nullptr if no scene is loaded.
 */
const Scenes::SceneDef* getActiveSceneDef(const entt::registry& registry);

/**
 * @brief Push a domain event emitted by a data-driven trigger or input transition.
 *
 * @param registry  Registry storing the scene event queue.
 * @param eventId   Logical identifier of the emitted event.
 * @param target    Optional target identifier or payload associated with the event.
 */
void pushSceneEvent(entt::registry& registry, std::string eventId, std::string target = {});

/**
 * @brief Drain all queued SceneEvents emitted since the last poll.
 *
 * @param registry  Registry storing the scene event queue.
 * @return Vector of drained SceneEvents in FIFO order.
 */
etl::vector<SceneEvent, 8> pollSceneEvents(entt::registry& registry);

/**
 * @brief Register an optional predicate checked by sceneSystem before processing
 *        scene input transitions, player movement, and tile triggers.
 *
 * @param registry   Registry storing scene flow state.
 * @param predicate  Predicate callback returning true while modal UI blocks scene input, or nullptr to clear.
 */
void setSceneModalPredicate(entt::registry& registry, SceneModalPredicate predicate);

/**
 * @brief Evaluate the registered modal predicate (returns false if none is set).
 *
 * @param registry  Registry to inspect.
 * @return true if a modal predicate is registered and returns true, false otherwise.
 */
bool isSceneModalBlocked(const entt::registry& registry);
