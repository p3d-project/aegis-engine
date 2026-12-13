/**
 * @file Timer.hpp
 * @brief Timer util to track if a duration has passed.
 * @author Nolan Kolb (TrueGiles / themoonwalker8692)
 */

#pragma once
#include "types/Types.hpp"
#include <cstdint>

/**
 * @brief Registers an external VBlank frame counter pointer used by all Timer instances.
 * @param frameSource Pointer to a monotonically increasing frame counter (may be nullptr).
 */
void setTimerFrameSource(const volatile int32_t* frameSource);

/**
 * @brief Returns the current frame count from the registered frame source (0 if none is set).
 * @return Current frame counter value.
 */
uint32_t getTimerFrame();

constexpr uint32_t TARGET_FPS = 60;

class Timer
{
  public:
    /**
     * @brief Starts a timer.
     *
     * @param durationSeconds How long it takes until the Timer is finished in seconds.
     */
    void start(ae::q20_12_t durationSeconds);

    /**
     * @brief Checks if the timer expired.
     *
     * @return Returns if the timer is finished.
     */
    bool isFinished() const;

    /**
     * @brief Gets duration of the timer.
     *
     * @return Duration in seconds.
     */
    ae::q20_12_t getDuration() const;

    /**
     * @brief Gets elapsed time since the timer was started.
     *
     * @return Elapsed time in seconds, or 0 if the timer is not running.
     */
    ae::q20_12_t getElapsed() const;

    /**
     * @brief Gets progress of how much of the time has passed.
     *
     * @return Progress ratio in [0, 1] (or 1 when duration is zero).
     */
    ae::q20_12_t getProgress() const;

  private:
    uint32_t startFrame = 0;
    uint32_t durationFrames = 0;
    bool running = false;
};
