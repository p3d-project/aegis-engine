/**
 * @file    Timer.cpp
 * @brief   Implements VBlank-driven fixed-point countdown timers.
 * @author  Nolan Kolb (TrueGiles / themoonwalker8692)
 */

#include "Timer.hpp"
#include "Logger.hpp"
#include "utils/MathUtils.hpp"

namespace
{
const volatile int32_t* timerFrameSource = nullptr;

uint32_t currentTimerFrame()
{
    return timerFrameSource != nullptr ? static_cast<uint32_t>(*timerFrameSource) : 0;
}
} // namespace

void setTimerFrameSource(const volatile int32_t* frameSource)
{
    timerFrameSource = frameSource;
}

uint32_t getTimerFrame()
{
    return currentTimerFrame();
}

void Timer::start(ae::q20_12_t durationSeconds)
{
    if (durationSeconds.raw_value() < 0)
    {
        logMessage(LogSeverity::WARNING, "Called with negative duration");
        durationSeconds = ae::q20_12_t{0};
    }
    startFrame = currentTimerFrame();
    durationFrames = static_cast<uint32_t>((static_cast<uint64_t>(durationSeconds.raw_value()) * TARGET_FPS) >> 12);
    running = true;
}

bool Timer::isFinished() const
{
    if (!running)
    {
        return true;
    }
    return (currentTimerFrame() - startFrame) >= durationFrames;
}

ae::q20_12_t Timer::getDuration() const
{
    return ae::q20_12_t::from_raw_value(
        static_cast<int32_t>((static_cast<uint64_t>(durationFrames) << 12) / TARGET_FPS));
}

ae::q20_12_t Timer::getElapsed() const
{
    if (!running)
    {
        return ae::q20_12_t{0};
    }
    uint32_t elapsedFrames = currentTimerFrame() - startFrame;
    return ae::q20_12_t::from_raw_value(
        static_cast<int32_t>((static_cast<uint64_t>(elapsedFrames) << 12) / TARGET_FPS));
}

ae::q20_12_t Timer::getProgress() const
{
    ae::q20_12_t duration = getDuration();
    if (duration.raw_value() == 0)
    {
        return ae::q20_12_t{1};
    }
    return ae::math::clamp(ae::math::div(getElapsed(), duration), ae::q20_12_t{0}, ae::q20_12_t{1});
}
