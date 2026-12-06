/**
 * @file    AudioSdl3.cpp
 * @brief   Multi-platform SDL3 (SDL_AudioStream) implementation of aegis::hal::Audio.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Audio.hpp"
#include "platform/sdl3/Sdl3Internal.hpp"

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
    uint8_t channels = 2;
    uint32_t sampleRate = 22050;
};

struct ActiveSfx
{
    int16_t sfxId = -1;
    size_t posFrames = 0;
    uint8_t volume = 255;
    uint8_t panning = 128;
};

SDL_AudioDeviceID gAudioDevice = 0;
SDL_AudioStream* gMusicStream = nullptr;
SDL_AudioStream* gSfxStream = nullptr;
AudioStreamCallback gStreamCb = nullptr;
void* gStreamUserData = nullptr;
uint8_t gStreamChannels = 2;
bool gStreamPaused = false;
std::mutex gAudioMutex;

std::string gDataBasePath;
std::vector<std::string> gSfxPaths;
std::vector<LoadedWav> gLoadedSfx;
ActiveSfx gActiveSfx{};
std::vector<int16_t> gMusicScratch;
std::vector<int16_t> gSfxScratch;

void SDLCALL sdlMusicStreamCallback(void*, SDL_AudioStream* stream, int additionalAmount, int)
{
    if (additionalAmount <= 0)
    {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(gAudioMutex);
        if (gStreamChannels == 0)
        {
            return;
        }
        const uint32_t bytesPerFrame = static_cast<uint32_t>(sizeof(int16_t)) * gStreamChannels;
        const uint32_t minFrames = (static_cast<uint32_t>(additionalAmount) + bytesPerFrame - 1u) / bytesPerFrame;
        // Pre-buffer at least 2048 frames (~64ms @ 32kHz) into SDL_AudioStream to prevent underruns.
        const uint32_t framesToPull = std::max<uint32_t>(minFrames, 2048u);
        const size_t sampleCount = static_cast<size_t>(framesToPull) * gStreamChannels;
        gMusicScratch.assign(sampleCount, 0);
        if (gStreamCb != nullptr && !gStreamPaused)
        {
            gStreamCb(framesToPull, gMusicScratch.data(), gStreamChannels, gStreamUserData);
        }
        SDL_PutAudioStreamData(stream, gMusicScratch.data(), static_cast<int>(sampleCount * sizeof(int16_t)));
    }
}

void SDLCALL sdlSfxStreamCallback(void*, SDL_AudioStream* stream, int additionalAmount, int)
{
    if (additionalAmount <= 0)
    {
        return;
    }
    const size_t totalSamples = static_cast<size_t>(additionalAmount) / sizeof(int16_t);
    {
        std::lock_guard<std::mutex> lock(gAudioMutex);
        gSfxScratch.assign(totalSamples, 0);
        if (gActiveSfx.sfxId >= 0 && static_cast<size_t>(gActiveSfx.sfxId) < gLoadedSfx.size())
        {
            const LoadedWav& wav = gLoadedSfx[static_cast<size_t>(gActiveSfx.sfxId)];
            if (wav.samples.empty())
            {
                gActiveSfx.sfxId = -1;
            }
            else
            {
                const size_t outFrames = totalSamples / 2u;
                const size_t srcFrames = wav.samples.size() / wav.channels;
                const int32_t vol = gActiveSfx.volume;
                const int32_t panRight = gActiveSfx.panning;
                const int32_t panLeft = 255 - panRight;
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
                    gSfxScratch[i * 2] = static_cast<int16_t>(((left * vol) >> 8) * panLeft >> 7);
                    gSfxScratch[i * 2 + 1] = static_cast<int16_t>(((right * vol) >> 8) * panRight >> 7);
                    ++gActiveSfx.posFrames;
                }
            }
        }
        SDL_PutAudioStreamData(stream, gSfxScratch.data(), static_cast<int>(totalSamples * sizeof(int16_t)));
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
        std::error_code ec;
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec))
        {
            continue;
        }
        for (const auto& entry : fs::directory_iterator(dir, ec))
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

namespace sdl3
{
void setAudioDataBasePath(const std::string& basePath)
{
    gDataBasePath = basePath;
}

void resumeAudioOnGesture()
{
    if (gAudioDevice != 0)
    {
        SDL_ResumeAudioDevice(gAudioDevice);
    }
}
} // namespace sdl3

bool initAudio(const void*)
{
    scanSfxDirectory();

    gAudioDevice = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (gAudioDevice == 0)
    {
        return true;
    }

    SDL_AudioSpec devSpec{};
    SDL_GetAudioDeviceFormat(gAudioDevice, &devSpec, nullptr);

    SDL_AudioSpec sfxSpec{};
    sfxSpec.freq = 22050;
    sfxSpec.format = SDL_AUDIO_S16;
    sfxSpec.channels = 2;

    gSfxStream = SDL_CreateAudioStream(&sfxSpec, &devSpec);
    if (gSfxStream != nullptr)
    {
        SDL_SetAudioStreamGetCallback(gSfxStream, sdlSfxStreamCallback, nullptr);
        SDL_BindAudioStream(gAudioDevice, gSfxStream);
    }
    SDL_ResumeAudioDevice(gAudioDevice);
    return true;
}

void shutdownAudio()
{
    closeAudioStream();
    if (gSfxStream != nullptr)
    {
        SDL_UnbindAudioStream(gSfxStream);
        SDL_DestroyAudioStream(gSfxStream);
        gSfxStream = nullptr;
    }
    if (gAudioDevice != 0)
    {
        SDL_CloseAudioDevice(gAudioDevice);
        gAudioDevice = 0;
    }
    gLoadedSfx.clear();
    gSfxPaths.clear();
}

bool openAudioStream(uint32_t sampleRate, uint8_t channels, uint32_t, AudioStreamCallback callback, void* userData)
{
    closeAudioStream();
    if (callback == nullptr || sampleRate == 0 || (channels != 1 && channels != 2) || gAudioDevice == 0)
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

    SDL_AudioSpec srcSpec{};
    srcSpec.freq = static_cast<int>(sampleRate);
    srcSpec.format = SDL_AUDIO_S16;
    srcSpec.channels = channels;

    SDL_AudioSpec devSpec{};
    SDL_GetAudioDeviceFormat(gAudioDevice, &devSpec, nullptr);

    gMusicStream = SDL_CreateAudioStream(&srcSpec, &devSpec);
    if (gMusicStream == nullptr)
    {
        return false;
    }
    SDL_SetAudioStreamGetCallback(gMusicStream, sdlMusicStreamCallback, nullptr);
    if (!SDL_BindAudioStream(gAudioDevice, gMusicStream))
    {
        SDL_DestroyAudioStream(gMusicStream);
        gMusicStream = nullptr;
        return false;
    }
    SDL_ResumeAudioDevice(gAudioDevice);
    return true;
}

void updateAudioStream()
{
    // SDL3 pulls samples asynchronously via sdlMusicStreamCallback.
}

void pauseAudioStream()
{
    std::lock_guard<std::mutex> lock(gAudioMutex);
    gStreamPaused = true;
}

void resumeAudioStream()
{
    std::lock_guard<std::mutex> lock(gAudioMutex);
    gStreamPaused = false;
    if (gAudioDevice != 0)
    {
        SDL_ResumeAudioDevice(gAudioDevice);
    }
}

void closeAudioStream()
{
    if (gMusicStream != nullptr)
    {
        SDL_UnbindAudioStream(gMusicStream);
        SDL_DestroyAudioStream(gMusicStream);
        gMusicStream = nullptr;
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

    SDL_AudioSpec srcSpec{};
    Uint8* wavBuf = nullptr;
    Uint32 wavLen = 0;
    if (!SDL_LoadWAV(gSfxPaths[sfxId].c_str(), &srcSpec, &wavBuf, &wavLen))
    {
        return;
    }

    SDL_AudioSpec dstSpec{};
    dstSpec.freq = 22050;
    dstSpec.format = SDL_AUDIO_S16;
    dstSpec.channels = 2;

    Uint8* dstBuf = nullptr;
    int dstLen = 0;
    if (SDL_ConvertAudioSamples(&srcSpec, wavBuf, static_cast<int>(wavLen), &dstSpec, &dstBuf, &dstLen))
    {
        const size_t sampleCount = static_cast<size_t>(dstLen) / sizeof(int16_t);
        std::lock_guard<std::mutex> lock(gAudioMutex);
        gLoadedSfx[sfxId].samples.resize(sampleCount);
        std::memcpy(gLoadedSfx[sfxId].samples.data(), dstBuf, static_cast<size_t>(dstLen));
        gLoadedSfx[sfxId].channels = 2;
        gLoadedSfx[sfxId].sampleRate = 22050;
        SDL_free(dstBuf);
    }
    SDL_free(wavBuf);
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
