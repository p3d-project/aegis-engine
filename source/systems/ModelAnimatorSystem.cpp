/**
 * @file    ModelAnimatorSystem.cpp
 * @brief   Implements pure ECS MDL3 skeletal/node animation playback.
 * @author  Gregory Munro (ggmini)
 */

#include "systems/ModelAnimatorSystem.hpp"

#include "core/Logger.hpp"
#include "core/Timer.hpp"
#include "utils/RenderUtils.hpp"

#include <cstring>
#include <string>

namespace
{
constexpr size_t ARENA_SIZE = 419192; // Number fetched from a python test file

const NodeTrack* findNodeTrack(const AnimationN* anim, int32_t nodeIndex)
{
    if (!anim)
    {
        return nullptr;
    }
    for (const NodeTrack& track : anim->tracks)
    {
        if (track.nodeIndex == nodeIndex)
        {
            return &track;
        }
    }
    return nullptr;
}
} // namespace

namespace aegis::modelAnimator
{

void reset(aegis::components::ModelAnimator& animator)
{
    if (animator.data)
    {
        // Destroy all animations -> nodetracks -> std::pmr::vector instances first
        animator.data->animations.clear();

        // Rewind arena so its buffer can be released safely
        if (animator.data->animArena)
        {
            animator.data->animArena->resource.release();
        }
        animator.data->animArena.reset();
        animator.data->animArenaBuffer.reset();
        animator.data.reset();
    }
    animator.currentAnimationIndex = 0;
    animator.currentFrame = 0;
    animator.currentAnimFrameDuration = 2;
    animator.loopAnimation = false;
}

void update(aegis::components::ModelAnimator& animator, ae::q20_12_t /*dt*/)
{
    if (!animator.data || animator.data->animations.empty() ||
        animator.currentAnimationIndex >= animator.data->animations.size())
    {
        return;
    }

    const int8_t duration = animator.currentAnimFrameDuration > 0 ? animator.currentAnimFrameDuration : 1;
    if (static_cast<int32_t>(getTimerFrame()) % duration != 0)
    {
        return;
    }

    animator.currentFrame++;
    // Wrap around the current frame if it exceeds the number of frames in the current animation
    if (animator.currentFrame >= animator.data->animations[animator.currentAnimationIndex].numFrames)
    {
        if (!animator.loopAnimation)
        {
            switchAnimation(animator, 0, true);
        }
        else
        {
            animator.currentFrame = 0; // Loop back to the first frame
        }
    }
}

bool loadAnimations(aegis::components::ModelAnimator& animator, FILE* f, uint32_t animCount)
{
    if (animCount == 0 || animCount > MAX_ANIMATIONS)
    {
        logMessage(LogSeverity::ERROR, "Invalid animation count in file: " + std::to_string(animCount));
        return false;
    }

    reset(animator);

    size_t currentSize = 0;
    auto alignUp = [](size_t val, size_t align) -> size_t
    { return (align <= 1) ? val : ((val + align - 1) & ~(align - 1)); };

    animator.data = std::make_unique<aegis::components::MDL3AnimationData>();
    auto& animData = *animator.data;
    animData.animArenaBuffer = std::make_unique<uint8_t[]>(ARENA_SIZE);
    animData.animArena = std::make_unique<AnimArena>(animData.animArenaBuffer.get(), ARENA_SIZE);

    animData.animations.resize(animCount);
    for (uint32_t i = 0; i < animCount; i++)
    {
        AnimationN& anim = animData.animations[i];

        if (fread(&anim.name, 1, 32, f) != 32 || fread(&anim.numFrames, sizeof(int16_t), 1, f) != 1 ||
            fread(&anim.fps, sizeof(int16_t), 1, f) != 1)
        {
            logMessage(LogSeverity::ERROR, "Failed to read animation header " + std::to_string(i));
            return false;
        }

        uint32_t trackCount = 0;
        if (fread(&trackCount, sizeof(uint32_t), 1, f) != 1)
        {
            logMessage(LogSeverity::ERROR, "Failed to read track count for animation " + std::to_string(i));
            return false;
        }
        if (trackCount > MAX_NODE_TRACKS)
        {
            logMessage(LogSeverity::ERROR,
                       "Animation " + std::to_string(i) + " has too many tracks: " + std::to_string(trackCount));
            return false;
        }

        anim.tracks.clear();
        for (uint32_t t = 0; t < trackCount; t++)
        {
            anim.tracks.emplace_back(*animData.animArena);
            NodeTrack& track = anim.tracks[t];

            if (fread(&track.nodeIndex, sizeof(int32_t), 1, f) != 1)
            {
                logMessage(LogSeverity::ERROR,
                           "Failed to read node index for animation " + std::to_string(i) + ", track " +
                               std::to_string(t));
                return false;
            }

            uint32_t posKeyCount = 0;
            if (fread(&posKeyCount, sizeof(uint32_t), 1, f) != 1)
            {
                logMessage(LogSeverity::ERROR,
                           "Failed to read position key count for animation " + std::to_string(i) + ", track " +
                               std::to_string(t));
                return false;
            }

            if (posKeyCount > 0)
            {
                currentSize = alignUp(currentSize, alignof(PositionKey));
                currentSize += static_cast<size_t>(posKeyCount) * sizeof(PositionKey);
                if (currentSize > ARENA_SIZE)
                {
                    logMessage(LogSeverity::ERROR, "Animation data exceeds reserved memory size");
                    return false;
                }
            }
            track.translations.resize(posKeyCount);
            for (uint32_t k = 0; k < posKeyCount; k++)
            {
                RawTrackTranslationData rawTrans;
                if (fread(&rawTrans, sizeof(RawTrackTranslationData), 1, f) != 1)
                {
                    logMessage(LogSeverity::ERROR,
                               "Failed to read position key for animation " + std::to_string(i) + ", track " +
                                   std::to_string(t) + ", key " + std::to_string(k));
                    return false;
                }
                track.translations[k].frame = rawTrans.frame;
                track.translations[k].x = rawTrans.x;
                track.translations[k].y = rawTrans.y;
                track.translations[k].z = rawTrans.z;
            }

            uint32_t rotKeyCount = 0;
            if (fread(&rotKeyCount, sizeof(uint32_t), 1, f) != 1)
            {
                logMessage(LogSeverity::ERROR,
                           "Failed to read rotation key count for animation " + std::to_string(i) + ", track " +
                               std::to_string(t));
                return false;
            }

            if (rotKeyCount > 0)
            {
                currentSize = alignUp(currentSize, alignof(QuaternionKey));
                currentSize += static_cast<size_t>(rotKeyCount) * sizeof(QuaternionKey);
                if (currentSize > ARENA_SIZE)
                {
                    logMessage(LogSeverity::ERROR, "Animation data exceeds reserved memory size");
                    return false;
                }
            }
            track.rotations.resize(rotKeyCount);
            for (uint32_t k = 0; k < rotKeyCount; k++)
            {
                RawTrackRotationData rawRot;
                if (fread(&rawRot, sizeof(RawTrackRotationData), 1, f) != 1)
                {
                    logMessage(LogSeverity::ERROR,
                               "Failed to read rotation key for animation " + std::to_string(i) + ", track " +
                                   std::to_string(t) + ", key " + std::to_string(k));
                    return false;
                }
                track.rotations[k].frame = rawRot.frame;
                track.rotations[k].x = rawRot.x;
                track.rotations[k].y = rawRot.y;
                track.rotations[k].z = rawRot.z;
                track.rotations[k].w = rawRot.w;
            }
        }
    }

    const int16_t fps = animData.animations[0].fps > 0 ? animData.animations[0].fps : 30;
    animator.currentAnimFrameDuration = static_cast<int8_t>(60 / fps);
    return true;
}

void applyTransformationForNode(const aegis::components::ModelAnimator& animator, int nodeIndex)
{
    if (!animator.data || animator.data->animations.empty() ||
        animator.currentAnimationIndex >= animator.data->animations.size())
    {
        return;
    }

    int32_t tx = 0;
    int32_t ty = 0;
    int32_t tz = 0;
    QuaternionKey rotKey{animator.currentFrame, 0, 0, 0, 4096};

    const NodeTrack* track = findNodeTrack(&animator.data->animations[animator.currentAnimationIndex], nodeIndex);
    if (track)
    {
        if (!track->translations.empty())
        {
            PositionKey posKey = aegis::render::samplePosition(track->translations, animator.currentFrame);
            tx = posKey.x;
            ty = posKey.y;
            tz = posKey.z;
        }
        if (!track->rotations.empty())
        {
            rotKey = aegis::render::sampleQuaternion(track->rotations, animator.currentFrame);
        }
    }

    if (tx != 0 || ty != 0 || tz != 0)
    {
        aegis::render::translateMatrix(tx, ty, tz);
    }

    aegis::render::rotateMatrixQuaternion(rotKey.x, rotKey.y, rotKey.z, rotKey.w);
}

void switchAnimation(aegis::components::ModelAnimator& animator, uint8_t animIndex, bool loop)
{
    if (animator.data && animIndex < animator.data->animations.size())
    {
        animator.currentAnimationIndex = animIndex;
        animator.currentFrame = 0;
        animator.loopAnimation = loop;
        const int16_t fps =
            animator.data->animations[animIndex].fps > 0 ? animator.data->animations[animIndex].fps : 30;
        animator.currentAnimFrameDuration = static_cast<int8_t>(60 / fps);
    }
}

uint8_t getCurrentAnimationIndex(const aegis::components::ModelAnimator& animator)
{
    return animator.currentAnimationIndex;
}

int findAnimationIndex(const aegis::components::ModelAnimator& animator, const char* clipName)
{
    if (!animator.data || !clipName || clipName[0] == '\0')
    {
        return -1;
    }
    for (std::size_t i = 0; i < animator.data->animations.size(); ++i)
    {
        if (std::strncmp(animator.data->animations[i].name, clipName, sizeof(animator.data->animations[i].name)) == 0)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

} // namespace aegis::modelAnimator

void modelAnimatorSystem(entt::registry& registry, ae::q20_12_t dt)
{
    for (auto [entity, animator] : registry.view<aegis::components::ModelAnimator>().each())
    {
        (void)entity;
        aegis::modelAnimator::update(animator, dt);
    }
}
