/**
 * @file    CameraTypes.hpp
 * @brief   Defines camera modes, keyframes, paths, and configuration structs.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "core/Geometry.hpp"
#include "types/NdsTypes.hpp"
#include "types/Types.hpp"
#include <etl/vector.h>

/**
 * @brief Controls how the camera behaves each frame.
 *
 * - Free   : first-person fly cam, d-pad moves, L/R rotates.
 * - Static : fixed eye and target, ignores all input.
 * - CCTV   : fixed eye position, target tracks the character.
 * - Follow : orbits behind the character, L/R adjusts orbit angle.
 * - Path   : plays back a @ref CameraPath keyframe sequence, then
 *            automatically returns to Follow when complete.
 */
enum class CameraMode : uint8_t
{
    FREE,
    STATIC,
    CCTV,
    FOLLOW,
    PATH
};

/**
 * @brief A single keyframe in a camera path.
 *
 * @see See CameraPath
 */
struct CameraKeyframe
{
    int time = 0;                   ///< Frame index at which this keyframe is reached.
    Vec3<ae::q20_12_t> eye = {};    ///< Camera eye position.
    Vec3<ae::q20_12_t> target = {}; ///< Look-at position.
};

/**
 * @brief An ordered list of keyframes defining a camera animation.
 *
 * The camera interpolates linearly between consecutive keyframes.
 * On completion the @ref CameraSystem switches to Follow mode.
 */
struct CameraPath
{
    etl::vector<CameraKeyframe, 100> keyframes;
};

/**
 * @brief Output of CameraSystem::update(), consumed by gluLookAt().
 */
struct CameraPosition
{
    Vec3<ae::q20_12_t> eye = {};    ///< Camera eye position.
    Vec3<ae::q20_12_t> target = {}; ///< Look-at point.
    Vec3<ae::q20_12_t> up = {};     ///< Up vector (default 0,1,0).
};

/**
 * @brief All parameters needed to configure a CameraSystem in one call.
 */
struct CameraConfig
{
    CameraMode mode = CameraMode::FOLLOW;

    // Static / CCTV — fixed eye position
    Vec3<ae::q20_12_t> eye = {};
    Vec3<ae::q20_12_t> target = {}; ///< Look-at point. Used by Static only.

    // Follow / Free
    ae::q20_12_t initialAngle{0};                               ///< Starting orbit angle in radians.
    ae::q20_12_t distance = ae::q20_12_t::from_raw_value(6144); ///< Distance from character to camera eye (1.5).
    ae::q20_12_t height = ae::q20_12_t::from_raw_value(2458);   ///< Eye height above the character origin (0.6).
    ae::q20_12_t lookAhead =
        ae::q20_12_t::from_raw_value(2048); ///< Distance ahead of the character for the look-at point (0.5).
    ae::q20_12_t angleIncrement = ae::q20_12_t::from_raw_value(205); ///< Radians rotated per frame on L/R input (0.05).
    ae::q20_12_t targetYOffset{0};                                   ///< Vertical offset added to follow target Y.
    bool isRotationLocked = false;                                   ///< Disable camera angle rotation on L/R input.
};
