/**
 * @file    ModelAnimatorSystem.hpp
 * @brief   Pure ECS system for MDL3 skeletal/node animation playback.
 * @author  Gregory Munro (ggmini)
 */

#pragma once

#include "components/ModelAnimator.hpp"
#include "types/Types.hpp"

#include <cstdint>
#include <cstdio>
#include <entt/entt.hpp>

namespace aegis::modelAnimator
{

/**
 * @brief Releases animation tracks and resets the keyframe arena.
 */
void reset(aegis::components::ModelAnimator& animator);

/**
 * @brief Advances the animation frame counter based on the engine timer frame.
 */
void update(aegis::components::ModelAnimator& animator, ae::q20_12_t dt);

/**
 * @brief Loads animation tracks from an open MDL3 file into the animator's keyframe arena.
 */
bool loadAnimations(aegis::components::ModelAnimator& animator, FILE* file, uint32_t animCount);

/**
 * @brief Applies translation and quaternion rotation transforms for a model node at the current frame.
 */
void applyTransformationForNode(const aegis::components::ModelAnimator& animator, int nodeIndex);

/**
 * @brief Switches to the requested animation clip index.
 */
void switchAnimation(aegis::components::ModelAnimator& animator, uint8_t animIndex, bool loop = false);

/**
 * @brief Returns the active animation clip index.
 */
uint8_t getCurrentAnimationIndex(const aegis::components::ModelAnimator& animator);

/**
 * @brief Resolves an animation clip index by name (case-sensitive), or -1 if not found.
 */
int findAnimationIndex(const aegis::components::ModelAnimator& animator, const char* clipName);

} // namespace aegis::modelAnimator

/**
 * @brief ECS system that ticks all ModelAnimator components.
 */
void modelAnimatorSystem(entt::registry& registry, ae::q20_12_t dt);
