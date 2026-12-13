/**
 * @file UIAnimationHandle.hpp
 * @brief Lightweight generation-checked handle used by callers to cancel/pause/query a running UI animation.
 * @author Oles Gedz (olesgedz)
 */

#pragma once

#include <cstdint>

class UIAnimator;

/**
 * @brief Non-owning control handle for a UIAnimation managed by UIAnimator.
 *
 * Uses a fixed-pool slot index and generation counter so handles require zero heap allocation
 * and never alias reused slots.
 */
class UIAnimationHandle
{
  public:
    UIAnimationHandle() = default;

    UIAnimationHandle(UIAnimator* owner, uint8_t slot, uint16_t gen) : owner_(owner), slot_(slot), gen_(gen)
    {
    }

    void cancel();
    void pause();
    void resume();
    void reverse();

    bool isValid() const;
    bool isPlaying() const;

    bool isRunning() const
    {
        return isPlaying();
    }

    bool isFinished() const
    {
        return !isValid();
    }

  private:
    UIAnimator* owner_ = nullptr;
    uint8_t slot_ = 0;
    uint16_t gen_ = 0;
};
