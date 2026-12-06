/**
 * @file    AudioNds.cpp
 * @brief   Nintendo DS (Maxmod9) implementation of aegis::hal::Audio.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Audio.hpp"

#include <cstring>
#include <etl/vector.h>
#include <maxmod9.h>
#include <nds.h>

namespace aegis::hal
{
namespace
{
AudioStreamCallback gStreamCallback = nullptr;
void* gStreamUserData = nullptr;
uint8_t gStreamChannels = 2;
bool gStreamOpen = false;
etl::vector<uint16_t, 32> gLoadedSfx;

mm_word maxmodStreamBridge(mm_word length, mm_addr dest, mm_stream_formats)
{
    if (gStreamCallback == nullptr || dest == nullptr)
    {
        return 0;
    }
    return static_cast<mm_word>(
        gStreamCallback(static_cast<uint32_t>(length), static_cast<int16_t*>(dest), gStreamChannels, gStreamUserData));
}
} // namespace

bool initAudio(const void* soundbankData)
{
    if (soundbankData != nullptr)
    {
        mmInitDefaultMem(const_cast<mm_addr>(soundbankData));
    }
    else
    {
        mm_ds_system sys{};
        sys.mod_count = 0;
        sys.samp_count = 0;
        sys.mem_bank = 0;
        sys.fifo_channel = FIFO_MAXMOD;
        mmInit(&sys);
    }
    gStreamOpen = false;
    gLoadedSfx.clear();
    return true;
}

void shutdownAudio()
{
    closeAudioStream();
    stopAllSfx();
    gLoadedSfx.clear();
}

bool openAudioStream(
    uint32_t sampleRate, uint8_t channels, uint32_t bufferSamples, AudioStreamCallback callback, void* userData)
{
    if (gStreamOpen)
    {
        closeAudioStream();
    }

    gStreamCallback = callback;
    gStreamUserData = userData;
    gStreamChannels = (channels == 1) ? 1 : 2;

    mm_stream stream{};
    stream.sampling_rate = static_cast<mm_word>(sampleRate);
    stream.buffer_length = static_cast<mm_word>(bufferSamples);
    stream.callback = maxmodStreamBridge;
    stream.format = (gStreamChannels == 1) ? MM_STREAM_16BIT_MONO : MM_STREAM_16BIT_STEREO;
    stream.timer = MM_TIMER0;
    stream.manual = true;

    mmStreamOpen(&stream);
    gStreamOpen = true;
    return true;
}

void updateAudioStream()
{
    if (gStreamOpen)
    {
        mmStreamUpdate();
    }
}

void pauseAudioStream()
{
    mmPause();
}

void resumeAudioStream()
{
    mmResume();
}

void closeAudioStream()
{
    if (gStreamOpen)
    {
        mmStreamClose();
        gStreamOpen = false;
    }
    gStreamCallback = nullptr;
    gStreamUserData = nullptr;
}

void loadSfx(uint16_t sfxId)
{
    for (uint16_t existing : gLoadedSfx)
    {
        if (existing == sfxId)
        {
            return;
        }
    }
    if (!gLoadedSfx.full())
    {
        gLoadedSfx.push_back(sfxId);
    }
    mmLoadEffect(static_cast<mm_word>(sfxId));
}

void playSfx(uint16_t sfxId, uint8_t volume, uint8_t panning)
{
    mmEffectCancelAll();
    mm_sound_effect effect{};
    effect.id = static_cast<mm_word>(sfxId);
    effect.rate = 1024;
    effect.handle = 0;
    effect.volume = static_cast<mm_byte>(volume);
    effect.panning = static_cast<mm_byte>(panning);
    const mm_sfxhand handle = mmEffectEx(&effect);
    if (handle != 0)
    {
        mmEffectRelease(handle);
    }
}

void stopAllSfx()
{
    mmEffectCancelAll();
}

} // namespace aegis::hal
