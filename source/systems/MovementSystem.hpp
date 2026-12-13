/**
 * @file    MovementSystem.hpp
 * @brief   Pure ECS movement system operating on aegis::components::Movement and aegis::components::Transform.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "components/ModelAnimator.hpp"
#include "components/Movement.hpp"
#include "components/Transform.hpp"
#include "systems/CameraSystem.hpp"
#include "types/CameraTypes.hpp"
#include "types/NdsTypes.hpp"
#include "types/Types.hpp"

#include <cstdint>
#include <entt/entt.hpp>

namespace aegis::movement
{

/**
 * @brief Applies runtime movement configuration (collision map, stairs, landings, spawn position).
 */
void configure(aegis::components::Movement& movement, const MovementConfig& config);

/**
 * @brief Sets the animation track indices used for walking and idle states.
 */
void setAnimationIndices(aegis::components::Movement& movement, int walkAnimIndex, int idleAnimIndex);

/**
 * @brief Enables movement updates for this component.
 */
void start(aegis::components::Movement& movement);

/**
 * @brief Disables movement updates for this component.
 */
void stop(aegis::components::Movement& movement);

/**
 * @brief Resets runtime state to inactive.
 */
void reset(aegis::components::Movement& movement);

/**
 * @brief Updates character movement, collision sliding, stair elevation, animation state, and optional Transform.
 */
void update(aegis::components::Movement& movement,
            aegis::components::Transform* transform,
            ae::q20_12_t dt,
            uint32_t keysHeld,
            CameraSystem* camera = nullptr,
            bool enableCharacterAnim = true,
            aegis::components::ModelAnimator* animator = nullptr);

/**
 * @brief Returns the current character position and facing angle in 3D space.
 */
CharacterPosition getPosition(const aegis::components::Movement& movement);

/**
 * @brief Returns the TileType at the character's current world position.
 */
TileType getCurrentTile(const aegis::components::Movement& movement);

/**
 * @brief Returns the TileType at the given grid coordinates (defaults to TileType::NO_COLLISION out of bounds).
 */
TileType getTileAt(const aegis::components::Movement& movement, int tileX, int tileZ);

/**
 * @brief Checks collision map bounds, TileType::COLLISION, and stair/landing elevation discontinuities.
 */
bool isTileWalkable(const aegis::components::Movement& movement, ae::q20_12_t worldX, ae::q20_12_t worldZ);

/**
 * @brief Computes ground elevation at world (x, z) across stairs, landings, and base height.
 */
ae::q20_12_t getGroundHeight(const aegis::components::Movement& movement, ae::q20_12_t x, ae::q20_12_t z);

} // namespace aegis::movement

/**
 * @brief ECS system that ticks all active Movement components (and syncs Transform if present).
 */
void movementSystem(entt::registry& registry,
                    ae::q20_12_t dt,
                    uint32_t keysHeld,
                    CameraSystem* camera = nullptr,
                    bool enableCharacterAnim = true);
