/**
 * @file    Model.hpp
 * @brief   Pure POD 3D MDL3 model ECS component stored by value in entt::registry.
 * @author  Gregory Munro (ggmini)
 */

#pragma once

#include "types/ModelTypes.hpp"

#include <memory>

namespace aegis::components
{

/**
 * @brief Live 3D MDL3 model component driven by ModelSystem.
 */
struct Model
{
    bool active = false;
    bool isAnimated = false;
    std::unique_ptr<MDL3Model> model;
};

} // namespace aegis::components
