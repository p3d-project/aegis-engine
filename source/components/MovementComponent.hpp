/**
 * @file MovementComponent.hpp
 * @brief Orchestrates the movement & view logic for a 3D environment view.
 * @author Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include <cstdint>

#include "types/CameraTypes.hpp"
#include "types/MovementTypes.hpp"
#include "types/ndsTypes.hpp"
#include "types/types.hpp"

#include "controllers/AnimationController.hpp"
#include "systems/CameraSystem.hpp"
#include "utils/MathUtils.hpp"

class MovementComponent
{
  public:
    bool active = false;

    void init();

    void destroy();

    /**
     * @brief Core update loop that calculates the character & camera movement
     *
     * @param dt Fixed-point delta time (currently unused).
     * @param keysHeld Currently held NDS key bitmask.
     * @param camera Optional active CameraSystem for movement angle and position sync.
     * @param enableCharacterAnim Whether to drive AnimationController idle/walk clips.
     */
    void update(ae::q20_12_t /*dt*/,
                uint32_t keysHeld,
                CameraSystem* camera = nullptr,
                bool enableCharacterAnim = true);

    /**
     * @brief Sets the animation track indices used for walking and idle states.
     */
    void setAnimationIndices(int walkAnimIndex, int idleAnimIndex);

    /**
     * @brief Configure the movement system
     *
     * Required to call before calling start().
     *
     * @param config The struct containing the movement configuration to apply.
     */
    void configureMovement(const MovementConfig& config);

    /**
     * @brief Start the update(ae::q20_12_t) loop by setting active to true
     *
     * Movement must be set by configureMovement() before start() can be called
     */
    void start();

    /**
     * @brief Stop the update(ae::q20_12_t) loop by setting active to false
     */
    void stop();

    /**
     * @brief Get the current character position.
     *
     * @return the character position & facing angle in 3D space
     */
    CharacterPosition isCharacterAt();

    /**
     * @brief Get the tile value at the current character position.
     *
     * @details Wrapper function for private isTileAt(int tileX, int tileY)
     * function. Tiles are invisible triggers in 3D space.
     *
     * @return the TileType at the current character position in 3D space
     */
    TileType isTileAt();

  private:
    ae::q20_12_t getGroundHeight(ae::q20_12_t x, ae::q20_12_t z) const;

    AnimationController* animationCtrl = AnimationController::getInstance();

    MovementConfig config;
    CameraMode cameraMode = CameraMode::STATIC;
    int walkAnim = 0;
    int idleAnim = 0;

    /**
     * @brief Get the tile value at the given position.
     *
     * @details If a TileType is not defined for the given position,
     * TileType defaults to TileType::NO_COLLISION.
     *
     * @return the TileType at the given position in 3D space
     */
    TileType isTileAt(int tileX, int tileY);

    /**
     * @brief Checks for collision at the given position
     *
     * @details Collision is TileType::COLLISION
     *
     * @return true if there is collision at the given position in 3D space, otherwise false
     */
    bool isTileWalkable(ae::q20_12_t worldX, ae::q20_12_t worldZ);
};
