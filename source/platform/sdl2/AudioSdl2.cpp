/**
 * @file    AudioSdl2.cpp
 * @brief   Native PC (SDL2 AudioDevice) implementation of aegis::hal::Audio.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Audio.hpp"
#include "platform/sdl2/Sdl2Internal.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace aegis::hal
{
namespace
{
struct LoadedWav
{
    std::vector<int16_t> samples;
    uint8_t channels = 1;
    uint32_t sampleRate = 22050;
};

struct ActiveSfx
{
    int16_t sfxId = -1;
    size_t posFrames = 0;
    uint8_t volume = 255;
    uint8_t panning = 128;
};

SDL_AudioDeviceID gStreamDev = 0;
SDL_AudioDeviceID gSfxDev = 0;
AudioStreamCallback gStreamCb = nullptr;
void* gStreamUserData = nullptr;
uint8_t gStreamChannels = 2;
bool gStreamPaused = false;
std::mutex gAudioMutex;

std::string gDataBasePath;
std::vector<std::string> gSfxPaths;
std::vector<LoadedWav> gLoadedSfx;
ActiveSfx gActiveSfx{};

void sdlStreamCallback(void*, Uint8* stream, int lenBytes)
{
    std::memset(stream, 0, static_cast<size_t>(lenBytes));
    std::lock_guard<std::mutex> lock(gAudioMutex);
    if (gStreamCb == nullptr || gStreamPaused || gStreamChannels == 0)
    {
        return;
    }
    const uint32_t bytesPerFrame = static_cast<uint32_t>(gStreamChannels) * sizeof(int16_t);
    const uint32_t framesRequested = static_cast<uint32_t>(lenBytes) / bytesPerFrame;
    if (framesRequested > 0)
    {
        gStreamCb(framesRequested, reinterpret_cast<int16_t*>(stream), gStreamChannels, gStreamUserData);
    }
}

void sdlSfxCallback(void*, Uint8* stream, int lenBytes)
{
    std::memset(stream, 0, static_cast<size_t>(lenBytes));
    std::lock_guard<std::mutex> lock(gAudioMutex);
    if (gActiveSfx.sfxId < 0 || static_cast<size_t>(gActiveSfx.sfxId) >= gLoadedSfx.size())
    {
        return;
    }
    const LoadedWav& wav = gLoadedSfx[static_cast<size_t>(gActiveSfx.sfxId)];
    if (wav.samples.empty())
    {
        gActiveSfx.sfxId = -1;
        return;
    }

    int16_t* out = reinterpret_cast<int16_t*>(stream);
    const size_t outFrames = static_cast<size_t>(lenBytes) / (2u * sizeof(int16_t));
    const size_t srcFrames = wav.samples.size() / wav.channels;
    const int32_t vol = gActiveSfx.volume;

    for (size_t i = 0; i < outFrames; ++i)
    {
        if (gActiveSfx.posFrames >= srcFrames)
        {
            gActiveSfx.sfxId = -1;
            break;
        }
        int32_t left = 0;
        int32_t right = 0;
        if (wav.channels == 1)
        {
            left = right = wav.samples[gActiveSfx.posFrames];
        }
        else
        {
            left = wav.samples[gActiveSfx.posFrames * 2];
            right = wav.samples[gActiveSfx.posFrames * 2 + 1];
        }
        out[i * 2] = static_cast<int16_t>((left * vol) >> 8);
        out[i * 2 + 1] = static_cast<int16_t>((right * vol) >> 8);
        ++gActiveSfx.posFrames;
    }
}

void scanSfxDirectory()
{
    namespace fs = std::filesystem;
    gSfxPaths.clear();
    const fs::path base(gDataBasePath);
    const fs::path candidates[] = {
        base / ".." / "assets" / "sfx",
        base / "sfx",
    };
    for (const auto& dir : candidates)
    {
        if (!fs::exists(dir) || !fs::is_directory(dir))
        {
            continue;
        }
        for (const auto& entry : fs::directory_iterator(dir))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".wav")
            {
                gSfxPaths.push_back(entry.path().generic_string());
            }
        }
        if (!gSfxPaths.empty())
        {
            std::sort(gSfxPaths.begin(), gSfxPaths.end());
            break;
        }
    }
}
} // namespace

namespace sdl2
{
void setAudioDataBasePath(const std::string& basePath)
{
    gDataBasePath = basePath;
}
} // namespace sdl2

bool initAudio(const void*)
{
    scanSfxDirectory();

    SDL_AudioSpec want{};
    want.freq = 22050;
    want.format = AUDIO_S16LSB;
    want.channels = 2;
    want.samples = 512;
    want.callback = sdlSfxCallback;

    gSfxDev = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (gSfxDev != 0)
    {
        SDL_PauseAudioDevice(gSfxDev, 0);
    }
    return true;
}

void shutdownAudio()
{
    closeAudioStream();
    if (gSfxDev != 0)
    {
        SDL_CloseAudioDevice(gSfxDev);
        gSfxDev = 0;
    }
    gLoadedSfx.clear();
    gSfxPaths.clear();
}

bool openAudioStream(
    uint32_t sampleRate, uint8_t channels, uint32_t bufferSamples, AudioStreamCallback callback, void* userData)
{
    closeAudioStream();
    if (callback == nullptr || sampleRate == 0 || (channels != 1 && channels != 2))
    {
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(gAudioMutex);
        gStreamCb = callback;
        gStreamUserData = userData;
        gStreamChannels = channels;
        gStreamPaused = false;
    }

    SDL_AudioSpec want{};
    want.freq = static_cast<int>(sampleRate);
    want.format = AUDIO_S16LSB;
    want.channels = channels;
    want.samples = static_cast<Uint16>(std::clamp<uint32_t>(bufferSamples / 2u, 256u, 2048u));
    want.callback = sdlStreamCallback;

    gStreamDev = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
    if (gStreamDev == 0)
    {
        return false;
    }
    SDL_PauseAudioDevice(gStreamDev, 0);
    return true;
}

void updateAudioStream()
{
    // SDL2 pulls samples asynchronously from sdlStreamCallback on its audio thread.
}

void pauseAudioStream()
{
    std::lock_guard<std::mutex> lock(gAudioMutex);
    gStreamPaused = true;
    if (gStreamDev != 0)
    {
        SDL_PauseAudioDevice(gStreamDev, 1);
    }
}

void resumeAudioStream()
{
    std::lock_guard<std::mutex> lock(gAudioMutex);
    gStreamPaused = false;
    if (gStreamDev != 0)
    {
        SDL_PauseAudioDevice(gStreamDev, 0);
    }
}

void closeAudioStream()
{
    if (gStreamDev != 0)
    {
        SDL_CloseAudioDevice(gStreamDev);
        gStreamDev = 0;
    }
    std::lock_guard<std::mutex> lock(gAudioMutex);
    gStreamCb = nullptr;
    gStreamUserData = nullptr;
    gStreamPaused = false;
}

void loadSfx(uint16_t sfxId)
{
    if (sfxId >= gSfxPaths.size())
    {
        return;
    }
    if (gLoadedSfx.size() <= sfxId)
    {
        gLoadedSfx.resize(static_cast<size_t>(sfxId) + 1u);
    }
    if (!gLoadedSfx[sfxId].samples.empty())
    {
        return;
    }

    SDL_AudioSpec wavSpec{};
    Uint8* wavBuf = nullptr;
    Uint32 wavLen = 0;
    if (SDL_LoadWAV(gSfxPaths[sfxId].c_str(), &wavSpec, &wavBuf, &wavLen) == nullptr)
    {
        return;
    }

    SDL_AudioCVT cvt{};
    if (SDL_BuildAudioCVT(&cvt, wavSpec.format, wavSpec.channels, wavSpec.freq, AUDIO_S16LSB, 2, 22050) >= 0)
    {
        cvt.len = static_cast<int>(wavLen);
        std::vector<Uint8> tmp(static_cast<size_t>(cvt.len) * static_cast<size_t>(cvt.len_mult));
        std::memcpy(tmp.data(), wavBuf, wavLen);
        cvt.buf = tmp.data();
        if (SDL_ConvertAudio(&cvt) == 0)
        {
            const size_t sampleCount = static_cast<size_t>(cvt.len_cvt) / sizeof(int16_t);
            std::lock_guard<std::mutex> lock(gAudioMutex);
            gLoadedSfx[sfxId].samples.resize(sampleCount);
            std::memcpy(gLoadedSfx[sfxId].samples.data(), cvt.buf, static_cast<size_t>(cvt.len_cvt));
            gLoadedSfx[sfxId].channels = 2;
            gLoadedSfx[sfxId].sampleRate = 22050;
        }
    }
    SDL_FreeWAV(wavBuf);
}

void playSfx(uint16_t sfxId, uint8_t volume, uint8_t panning)
{
    loadSfx(sfxId);
    std::lock_guard<std::mutex> lock(gAudioMutex);
    gActiveSfx.sfxId = static_cast<int16_t>(sfxId);
    gActiveSfx.posFrames = 0;
    gActiveSfx.volume = volume;
    gActiveSfx.panning = panning;
}

void stopAllSfx()
{
    std::lock_guard<std::mutex> lock(gAudioMutex);
    gActiveSfx.sfxId = -1;
    gActiveSfx.posFrames = 0;
}

} // namespace aegis::hal
