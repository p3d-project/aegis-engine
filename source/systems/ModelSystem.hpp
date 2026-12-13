/**
 * @file    ModelSystem.hpp
 * @brief   Pure ECS system for loading and rendering 3D MDL3 models.
 * @author  Gregory Munro (ggmini)
 */

#pragma once

#include "components/Model.hpp"
#include "components/ModelAnimator.hpp"
#include "components/Transform.hpp"
#include "types/Types.hpp"

#include <entt/entt.hpp>
#include <string>

namespace aegis::model
{

/**
 * @brief Releases uploaded GPU textures and frees the loaded MDL3 model.
 */
void reset(aegis::components::Model& modelComp);

/**
 * @brief Loads an MDL3 mesh (and optional embedded animations into @p animator) from disk.
 */
bool loadMesh(aegis::components::Model& modelComp,
              const std::string& meshFilePath,
              bool animated = false,
              aegis::components::ModelAnimator* animator = nullptr);

/**
 * @brief Renders a loaded MDL3 model using optional Transform and ModelAnimator components.
 */
void drawModel(const aegis::components::Model& modelComp,
               const aegis::components::Transform* transform = nullptr,
               const aegis::components::ModelAnimator* animator = nullptr);

} // namespace aegis::model

/**
 * @brief ECS system that renders all active Model components using their sibling Transform and ModelAnimator.
 */
void modelSystem(entt::registry& registry);
