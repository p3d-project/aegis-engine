/**
 * @file    Movement.hpp
 * @brief   Pure POD movement ECS component stored by value in entt::registry.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "types/MovementTypes.hpp"

namespace aegis::components
{

/**
 * @brief Live 3D character movement state driven by MovementSystem.
 */
struct Movement
{
    bool active = false;
    MovementConfig config{};
    int walkAnim = 0;
    int idleAnim = 0;
};

} // namespace aegis::components
