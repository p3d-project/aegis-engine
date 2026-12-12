/**
 * @file    MovementSystem.hpp
 * @brief   Pure ECS movement system and runtime state operating on Components::Transform & MovementConfig.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "components_generated.h"
#include "systems/CameraSystem.hpp"
#include "types/CameraTypes.hpp"
#include "types/MovementTypes.hpp"
#include "types/NdsTypes.hpp"
#include "types/Types.hpp"

#include <cstdint>
#include <entt/entt.hpp>

/**
 * @brief Non-serializable per-entity movement runtime state attached alongside FlatBuffers Components::Movement.
 */
struct MovementRuntimeState
{
    bool active = false;
    MovementConfig config{};
    int walkAnim = 0;
    int idleAnim = 0;
};

namespace aegis::movement
{

/**
 * @brief Applies runtime movement configuration (collision map, stairs, landings, spawn position).
 */
void configure(MovementRuntimeState& state, const MovementConfig& config);

/**
 * @brief Sets the animation track indices used for walking and idle states.
 */
void setAnimationIndices(MovementRuntimeState& state, int walkAnimIndex, int idleAnimIndex);

/**
 * @brief Enables movement updates for this runtime state.
 */
void start(MovementRuntimeState& state);

/**
 * @brief Disables movement updates for this runtime state.
 */
void stop(MovementRuntimeState& state);

/**
 * @brief Resets runtime state to inactive.
 */
void reset(MovementRuntimeState& state);

/**
 * @brief Updates character movement, collision sliding, stair elevation, animation state, and optional Transform.
 *
 * When @p transform is non-null, its mutable FlatBuffers fields (`x`, `y`, `z`, `facing_angle`) are updated in-place.
 */
void update(MovementRuntimeState& state,
            Components::Transform* transform,
            ae::q20_12_t dt,
            uint32_t keysHeld,
            CameraSystem* camera = nullptr,
            bool enableCharacterAnim = true);

/**
 * @brief Returns the current character position and facing angle in 3D space.
 */
CharacterPosition getPosition(const MovementRuntimeState& state);

/**
 * @brief Returns the TileType at the character's current world position.
 */
TileType getCurrentTile(const MovementRuntimeState& state);

/**
 * @brief Returns the TileType at the given grid coordinates (defaults to TileType::NO_COLLISION out of bounds).
 */
TileType getTileAt(const MovementRuntimeState& state, int tileX, int tileZ);

/**
 * @brief Checks collision map bounds, TileType::COLLISION, and stair/landing elevation discontinuities.
 */
bool isTileWalkable(const MovementRuntimeState& state, ae::q20_12_t worldX, ae::q20_12_t worldZ);

/**
 * @brief Computes ground elevation at world (x, z) across stairs, landings, and base height.
 */
ae::q20_12_t getGroundHeight(const MovementRuntimeState& state, ae::q20_12_t x, ae::q20_12_t z);

} // namespace aegis::movement

/**
 * @brief ECS system that ticks all active MovementRuntimeState entities (and syncs Components::Transform* if present).
 */
void movementSystem(entt::registry& registry,
                    ae::q20_12_t dt,
                    uint32_t keysHeld,
                    CameraSystem* camera = nullptr,
                    bool enableCharacterAnim = true);
