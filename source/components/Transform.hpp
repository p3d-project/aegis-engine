/**
 * @file    Transform.hpp
 * @brief   Pure POD 3D transform ECS component stored by value in entt::registry.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "types/Types.hpp"

namespace aegis::components
{

/**
 * @brief Live 3D world position and facing angle (Q20.12 fixed-point).
 */
struct Transform
{
    ae::q20_12_t x{0};
    ae::q20_12_t y{0};
    ae::q20_12_t z{0};
    ae::q20_12_t facingAngle{0};
};

} // namespace aegis::components
