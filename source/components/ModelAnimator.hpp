/**
 * @file    ModelAnimator.hpp
 * @brief   Pure POD 3D MDL3 skeletal animation ECS component stored by value in entt::registry.
 * @author  Gregory Munro (ggmini)
 */

#pragma once

#include "types/ModelTypes.hpp"

#include <cstdint>
#include <etl/vector.h>
#include <memory>

namespace aegis::components
{

/**
 * @brief Heap-owned MDL3 animation clip storage and monotonic keyframe arena.
 * @details Kept behind std::unique_ptr so ModelAnimator remains small (~12 bytes) inside EnTT packed pages on NDS.
 */
struct MDL3AnimationData
{
    std::unique_ptr<uint8_t[]> animArenaBuffer;
    std::unique_ptr<AnimArena> animArena;
    etl::vector<AnimationN, MAX_ANIMATIONS> animations;
};

/**
 * @brief Live MDL3 animation playback state and keyframe arena driven by ModelAnimatorSystem.
 */
struct ModelAnimator
{
    std::unique_ptr<MDL3AnimationData> data;

    uint8_t currentAnimationIndex = 0;
    int16_t currentFrame = 0;
    int8_t currentAnimFrameDuration = 2; ///< Frames to wait before advancing the animation.
    bool loopAnimation = false;
};

} // namespace aegis::components
