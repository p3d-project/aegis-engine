/**
 * @file CameraSystem.hpp
 * @brief Manages the camera for a 3D environment view.
 *
 * Owns all camera state (position, angle, path playback). Call configure()
 * once on room load, then update() every frame to get the gluLookAt arguments.
 *
 * @author Oles Gedz (olesgedz)
 */

#pragma once
#include <cstdint>

#include "core/Geometry.hpp"
#include "types/CameraTypes.hpp"
#include "types/MovementTypes.hpp"
#include "utils/MathUtils.hpp"

#include <entt/entt.hpp>
#include <etl/vector.h>

class CameraSystem
{
  public:
    void init();

    void shutdown();

    /**
     * @brief Core update loop that advances camera state.
     *
     * @param dt Fixed-point delta time (currently unused).
     * @param keysHeld Currently held NDS key bitmask.
     */
    void update(ae::q20_12_t dt, uint32_t keysHeld);

    void configure(const CameraConfig& config);

    void setMode(CameraMode newMode);

    void setPath(const CameraPath* newPath);

    void setCharacterPosition(const CharacterPosition& newCharPos);

    void start();

    void stop();

    bool isActive() const
    {
        return active;
    }

    /** @brief Returns the current camera mode. */
    CameraMode getMode() const
    {
        return mode;
    }

    /** @brief Returns the current orbit angle in radians. */
    ae::q20_12_t getAngle() const
    {
        return angle;
    }

    /** @brief Returns true once the Path playback has reached its last keyframe. */
    bool isPathComplete() const
    {
        return pathDone;
    }

    /**
     * @brief Returns the angle that maps the UP key to "move away from camera".
     *
     * For Follow/Free returns the current orbit angle. For CCTV/Static
     * computes atan2 from the fixed eye position toward the character, so
     * movement direction stays correct regardless of where the camera is mounted.
     *
     * @return Angle in radians.
     */
    ae::q20_12_t getMovementAngle() const;

    /**
     * @brief Returns the camera position.
     *
     * camPos gets updated in the CameraSystem:update(ae::q20_12_t) loop. This is a temporary
     * helper function that should get removed while certain parts of the
     * game still do not comply with aegis-engine.
     *
     * @todo In practice, code that needs to recieve the CameraPosition should capture
     * CameraPosition as a Event, which automatically gets broadcasted during the
     * CameraSystem::update(ae::q20_12_t) loop.
     *
     * @return The latest camera position.
     */
    CameraPosition getCameraPosition() const
    {
        return camPos;
    }

  private:
    bool active = false;
    CameraMode mode = CameraMode::FOLLOW;

    Vec3<ae::q20_12_t> currentPos = {};
    Vec3<ae::q20_12_t> targetPos = {};

    CharacterPosition charPos = {};
    CameraPosition camPos = {};
    ae::q20_12_t angle{0};
    ae::q20_12_t distance = ae::q20_12_t::from_raw_value(6144);      // 1.5
    ae::q20_12_t height = ae::q20_12_t::from_raw_value(2458);        // 0.6
    ae::q20_12_t lookAhead = ae::q20_12_t::from_raw_value(2048);     // 0.5
    ae::q20_12_t angleIncrement = ae::q20_12_t::from_raw_value(205); // 0.05
    ae::q20_12_t freeCameraSpeed = ae::q20_12_t::from_raw_value(82); // 0.02
    bool isRotationLocked = false;

    // Path playback state
    const CameraPath* path = nullptr;
    int pathFrame = 0;
    int pathKeyIndex = 0;
    bool pathDone = false;

    // Free mode state
    bool freeInitialised = false;
};

/**
 * @brief Per-frame ECS camera system wrapper: updates CameraSystem stored in registry.ctx() when active.
 */
void cameraSystem(entt::registry& registry);
