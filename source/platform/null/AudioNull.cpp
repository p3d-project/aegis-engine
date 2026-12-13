/**
 * @file    AudioNull.cpp
 * @brief   Headless host-test implementation of aegis::hal::Audio.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Audio.hpp"

namespace aegis::hal
{

bool initAudio(const void*)
{
    return true;
}

void shutdownAudio()
{
}

bool openAudioStream(uint32_t, uint8_t, uint32_t, AudioStreamCallback, void*)
{
    return true;
}

void updateAudioStream()
{
}

void pauseAudioStream()
{
}

void resumeAudioStream()
{
}

void closeAudioStream()
{
}

void loadSfx(uint16_t)
{
}

void playSfx(uint16_t, uint8_t, uint8_t)
{
}

void stopAllSfx()
{
}

} // namespace aegis::hal
