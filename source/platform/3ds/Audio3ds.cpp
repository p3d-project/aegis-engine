/**
 * @file    Audio3ds.cpp
 * @brief   Native Nintendo 3DS (libctru NDSP hardware DSP) implementation of aegis::hal::Audio.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Audio.hpp"
#include "platform/3ds/CtrInternal.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace aegis::hal
{
namespace
{
constexpr int kMusicCh = 0;
constexpr int kSfxCh = 1;
constexpr int kStreamBufCount = 2;

struct LoadedWav3ds
{
    int16_t* pcmLinear = nullptr;
    uint32_t frameCount = 0;
    uint32_t sampleRate = 22050;
    uint8_t channels = 1;
};

bool gNdspReady = false;
std::string gDataBasePath;
std::vector<std::string> gSfxPaths;
std::vector<LoadedWav3ds> gLoadedSfx;
ndspWaveBuf gSfxWaveBuf{};

// Streaming channel state
AudioStreamCallback gStreamCb = nullptr;
void* gStreamUserData = nullptr;
uint8_t gStreamChannels = 1;
uint32_t gStreamFramesPerBuf = 1024;
bool gStreamActive = false;
bool gStreamPaused = false;
int16_t* gStreamPcm[kStreamBufCount] = {nullptr, nullptr};
ndspWaveBuf gStreamWaveBuf[kStreamBufCount]{};

void scanSfxDirectory()
{
    gSfxPaths.clear();
    const std::string candidates[2] = {
        gDataBasePath + "sfx",
        gDataBasePath + "../assets/sfx",
    };
    for (const auto& dirPath : candidates)
    {
        DIR* dir = opendir(dirPath.c_str());
        if (dir == nullptr)
        {
            continue;
        }
        while (struct dirent* ent = readdir(dir))
        {
            std::string name(ent->d_name);
            if (name.size() > 4 && name.compare(name.size() - 4, 4, ".wav") == 0)
            {
                gSfxPaths.push_back(dirPath + "/" + name);
            }
        }
        closedir(dir);
        if (!gSfxPaths.empty())
        {
            std::sort(gSfxPaths.begin(), gSfxPaths.end());
            break;
        }
    }
}

bool loadWavFile(const std::string& path, LoadedWav3ds& out)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (f == nullptr)
    {
        return false;
    }

    uint8_t riff[12];
    if (std::fread(riff, 1, 12, f) != 12 || std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(riff + 8, "WAVE", 4) != 0)
    {
        std::fclose(f);
        return false;
    }

    uint16_t audioFmt = 0;
    uint16_t numCh = 0;
    uint32_t sampleRate = 0;
    uint16_t bitsPerSample = 0;
    std::vector<uint8_t> rawData;

    uint8_t chunkHdr[8];
    while (std::fread(chunkHdr, 1, 8, f) == 8)
    {
        const uint32_t chunkSize = static_cast<uint32_t>(chunkHdr[4]) | (static_cast<uint32_t>(chunkHdr[5]) << 8) |
                                   (static_cast<uint32_t>(chunkHdr[6]) << 16) |
                                   (static_cast<uint32_t>(chunkHdr[7]) << 24);
        if (std::memcmp(chunkHdr, "fmt ", 4) == 0 && chunkSize >= 16)
        {
            uint8_t fmt[16];
            if (std::fread(fmt, 1, 16, f) != 16)
            {
                break;
            }
            audioFmt = static_cast<uint16_t>(fmt[0] | (fmt[1] << 8));
            numCh = static_cast<uint16_t>(fmt[2] | (fmt[3] << 8));
            sampleRate = static_cast<uint32_t>(fmt[4]) | (static_cast<uint32_t>(fmt[5]) << 8) |
                         (static_cast<uint32_t>(fmt[6]) << 16) | (static_cast<uint32_t>(fmt[7]) << 24);
            bitsPerSample = static_cast<uint16_t>(fmt[14] | (fmt[15] << 8));
            if (chunkSize > 16)
            {
                std::fseek(f, static_cast<long>(chunkSize - 16), SEEK_CUR);
            }
        }
        else if (std::memcmp(chunkHdr, "data", 4) == 0)
        {
            rawData.resize(chunkSize);
            if (std::fread(rawData.data(), 1, chunkSize, f) != chunkSize)
            {
                rawData.clear();
            }
            break;
        }
        else
        {
            std::fseek(f, static_cast<long>(chunkSize + (chunkSize & 1u)), SEEK_CUR);
        }
    }
    std::fclose(f);

    if (audioFmt != 1 || (numCh != 1 && numCh != 2) || sampleRate == 0 || rawData.empty())
    {
        return false;
    }

    if (bitsPerSample == 16)
    {
        const uint32_t samples = static_cast<uint32_t>(rawData.size() / sizeof(int16_t));
        int16_t* buf = static_cast<int16_t*>(linearAlloc(samples * sizeof(int16_t)));
        if (buf == nullptr)
        {
            return false;
        }
        std::memcpy(buf, rawData.data(), samples * sizeof(int16_t));
        DSP_FlushDataCache(buf, samples * sizeof(int16_t));
        out.pcmLinear = buf;
        out.frameCount = samples / numCh;
        out.sampleRate = sampleRate;
        out.channels = static_cast<uint8_t>(numCh);
        return true;
    }
    if (bitsPerSample == 8)
    {
        const uint32_t samples = static_cast<uint32_t>(rawData.size());
        int16_t* buf = static_cast<int16_t*>(linearAlloc(samples * sizeof(int16_t)));
        if (buf == nullptr)
        {
            return false;
        }
        for (uint32_t i = 0; i < samples; ++i)
        {
            buf[i] = static_cast<int16_t>((static_cast<int>(rawData[i]) - 128) << 8);
        }
        DSP_FlushDataCache(buf, samples * sizeof(int16_t));
        out.pcmLinear = buf;
        out.frameCount = samples / numCh;
        out.sampleRate = sampleRate;
        out.channels = static_cast<uint8_t>(numCh);
        return true;
    }
    return false;
}

void fillAndQueueStreamBuf(int idx)
{
    if (!gStreamActive || gStreamCb == nullptr || gStreamPcm[idx] == nullptr)
    {
        return;
    }
    const size_t totalSamples = static_cast<size_t>(gStreamFramesPerBuf) * gStreamChannels;
    if (gStreamPaused)
    {
        std::memset(gStreamPcm[idx], 0, totalSamples * sizeof(int16_t));
    }
    else
    {
        const uint32_t written = gStreamCb(gStreamFramesPerBuf, gStreamPcm[idx], gStreamChannels, gStreamUserData);
        if (written < gStreamFramesPerBuf)
        {
            const size_t offset = static_cast<size_t>(written) * gStreamChannels;
            std::memset(gStreamPcm[idx] + offset, 0, (totalSamples - offset) * sizeof(int16_t));
        }
    }
    DSP_FlushDataCache(gStreamPcm[idx], static_cast<u32>(totalSamples * sizeof(int16_t)));
    std::memset(&gStreamWaveBuf[idx], 0, sizeof(ndspWaveBuf));
    gStreamWaveBuf[idx].data_vaddr = gStreamPcm[idx];
    gStreamWaveBuf[idx].nsamples = gStreamFramesPerBuf;
    gStreamWaveBuf[idx].looping = false;
    ndspChnWaveBufAdd(kMusicCh, &gStreamWaveBuf[idx]);
}
} // namespace

namespace ctr
{
void setAudioDataBasePath(const std::string& basePath)
{
    gDataBasePath = basePath;
}

void pumpAudio3ds()
{
    if (!gNdspReady || !gStreamActive)
    {
        return;
    }
    for (int i = 0; i < kStreamBufCount; ++i)
    {
        if (gStreamWaveBuf[i].status == NDSP_WBUF_DONE || gStreamWaveBuf[i].status == NDSP_WBUF_FREE)
        {
            fillAndQueueStreamBuf(i);
        }
    }
}
} // namespace ctr

bool initAudio(const void*)
{
    scanSfxDirectory();
    if (R_SUCCEEDED(ndspInit()))
    {
        gNdspReady = true;
        ndspSetOutputMode(NDSP_OUTPUT_STEREO);
        ndspChnSetInterp(kMusicCh, NDSP_INTERP_LINEAR);
        ndspChnSetInterp(kSfxCh, NDSP_INTERP_LINEAR);
    }
    return true;
}

void shutdownAudio()
{
    closeAudioStream();
    if (gNdspReady)
    {
        ndspChnReset(kSfxCh);
        ndspExit();
        gNdspReady = false;
    }
    for (auto& wav : gLoadedSfx)
    {
        if (wav.pcmLinear != nullptr)
        {
            linearFree(wav.pcmLinear);
            wav.pcmLinear = nullptr;
        }
    }
    gLoadedSfx.clear();
    gSfxPaths.clear();
}

bool openAudioStream(
    uint32_t sampleRate, uint8_t channels, uint32_t bufferSamples, AudioStreamCallback callback, void* userData)
{
    closeAudioStream();
    if (!gNdspReady || callback == nullptr || sampleRate == 0 || (channels != 1 && channels != 2))
    {
        return false;
    }

    gStreamCb = callback;
    gStreamUserData = userData;
    gStreamChannels = channels;
    gStreamFramesPerBuf = std::clamp<uint32_t>(bufferSamples, 512u, 4096u);
    gStreamPaused = false;

    const size_t bytesPerBuf = static_cast<size_t>(gStreamFramesPerBuf) * channels * sizeof(int16_t);
    for (int i = 0; i < kStreamBufCount; ++i)
    {
        gStreamPcm[i] = static_cast<int16_t*>(linearAlloc(bytesPerBuf));
        if (gStreamPcm[i] == nullptr)
        {
            closeAudioStream();
            return false;
        }
        std::memset(gStreamPcm[i], 0, bytesPerBuf);
        std::memset(&gStreamWaveBuf[i], 0, sizeof(ndspWaveBuf));
    }

    ndspChnReset(kMusicCh);
    ndspChnSetInterp(kMusicCh, NDSP_INTERP_LINEAR);
    ndspChnSetRate(kMusicCh, static_cast<float>(sampleRate));
    ndspChnSetFormat(kMusicCh, (channels == 2) ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
    float mix[12] = {1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    ndspChnSetMix(kMusicCh, mix);

    gStreamActive = true;
    for (int i = 0; i < kStreamBufCount; ++i)
    {
        fillAndQueueStreamBuf(i);
    }
    return true;
}

void updateAudioStream()
{
    ctr::pumpAudio3ds();
}

void pauseAudioStream()
{
    gStreamPaused = true;
    if (gNdspReady)
    {
        ndspChnSetPaused(kMusicCh, true);
    }
}

void resumeAudioStream()
{
    gStreamPaused = false;
    if (gNdspReady)
    {
        ndspChnSetPaused(kMusicCh, false);
    }
}

void closeAudioStream()
{
    gStreamActive = false;
    gStreamPaused = false;
    if (gNdspReady)
    {
        ndspChnWaveBufClear(kMusicCh);
        ndspChnReset(kMusicCh);
    }
    for (int i = 0; i < kStreamBufCount; ++i)
    {
        if (gStreamPcm[i] != nullptr)
        {
            linearFree(gStreamPcm[i]);
            gStreamPcm[i] = nullptr;
        }
        std::memset(&gStreamWaveBuf[i], 0, sizeof(ndspWaveBuf));
    }
    gStreamCb = nullptr;
    gStreamUserData = nullptr;
}

void loadSfx(uint16_t sfxId)
{
    if (!gNdspReady || sfxId >= gSfxPaths.size())
    {
        return;
    }
    if (gLoadedSfx.size() <= sfxId)
    {
        gLoadedSfx.resize(static_cast<size_t>(sfxId) + 1u);
    }
    if (gLoadedSfx[sfxId].pcmLinear != nullptr)
    {
        return;
    }
    loadWavFile(gSfxPaths[sfxId], gLoadedSfx[sfxId]);
}

void playSfx(uint16_t sfxId, uint8_t volume, uint8_t panning)
{
    if (!gNdspReady)
    {
        return;
    }
    if (sfxId >= gLoadedSfx.size() || gLoadedSfx[sfxId].pcmLinear == nullptr)
    {
        loadSfx(sfxId);
    }
    if (sfxId >= gLoadedSfx.size() || gLoadedSfx[sfxId].pcmLinear == nullptr)
    {
        return;
    }

    const LoadedWav3ds& wav = gLoadedSfx[sfxId];
    ndspChnWaveBufClear(kSfxCh);
    ndspChnSetInterp(kSfxCh, NDSP_INTERP_LINEAR);
    ndspChnSetRate(kSfxCh, static_cast<float>(wav.sampleRate));
    ndspChnSetFormat(kSfxCh, (wav.channels == 2) ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);

    const float v = static_cast<float>(volume) / 255.0f;
    const float pan = static_cast<float>(panning) / 255.0f;
    float mix[12] = {v * (1.0f - pan * 0.5f), v * (0.5f + pan * 0.5f), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    ndspChnSetMix(kSfxCh, mix);

    std::memset(&gSfxWaveBuf, 0, sizeof(ndspWaveBuf));
    gSfxWaveBuf.data_vaddr = wav.pcmLinear;
    gSfxWaveBuf.nsamples = wav.frameCount;
    gSfxWaveBuf.looping = false;
    ndspChnWaveBufAdd(kSfxCh, &gSfxWaveBuf);
}

void stopAllSfx()
{
    if (gNdspReady)
    {
        ndspChnWaveBufClear(kSfxCh);
    }
}

} // namespace aegis::hal
