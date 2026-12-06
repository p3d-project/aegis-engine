/**
 * @file    AudioSystem.cpp
 * @brief   Implements Maxmod QOA music streaming and sound effect playback.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#define QOA_IMPLEMENTATION
#include "AudioSystem.hpp"
#include "core/Logger.hpp"
#include "utils/MathUtils.hpp"

#include <cstring>
#include <nds.h>
#include <p3d-qoa>

namespace
{
AudioContext* activeAudioContext = nullptr;

AudioContext& getAudioContext(entt::registry& registry)
{
    return registry.ctx().contains<AudioContext>() ? registry.ctx().get<AudioContext>()
                                                   : registry.ctx().emplace<AudioContext>();
}

int getFrame(AudioContext& ctx)
{
    if (!ctx.qp)
    {
        return 0;
    }
    return ctx.qp->samplePos / QOA_FRAME_LEN;
}

void seekFrame(AudioContext& ctx, int frame)
{
    if (!ctx.qp || !ctx.qp->file)
    {
        logMessage(LogSeverity::WARNING, "Called on null audio player or file");
        return;
    }

    if (frame < 0)
    {
        frame = 0;
    }
    if (frame > (int)ctx.qp->info.samples / QOA_FRAME_LEN)
    {
        frame = ctx.qp->info.samples / QOA_FRAME_LEN;
    }

    ctx.qp->samplePos = frame * QOA_FRAME_LEN;
    ctx.qp->sampleDataLen = 0;
    ctx.qp->sampleDataPos = 0;

    uint32_t offset = ctx.qp->firstFramePos + frame * qoa_max_frame_size(&ctx.qp->info);
    fseek(ctx.qp->file, offset, SEEK_SET);
}

void setLoop(AudioContext& ctx, ae::q20_12_t startTime, ae::q20_12_t endTime)
{
    if (!ctx.qp)
    {
        logMessage(LogSeverity::WARNING, "Called with null audio player");
        return;
    }

    ctx.isLoopingEnabled = true;

    // use 64-bit integers to prevent overflow
    // .raw_value() returns the number pre-multiplied by 2^12, so we shift right by 12
    int64_t startSample = ((int64_t)startTime.raw_value() * ctx.qp->info.samplerate) >> 12;
    ctx.startFrame = startSample / QOA_FRAME_LEN;

    if (endTime != ae::q20_12_t{-1})
    {
        int64_t endSample = ((int64_t)endTime.raw_value() * ctx.qp->info.samplerate) >> 12;
        ctx.endFrame = endSample / QOA_FRAME_LEN;
    }
    else
    {
        ctx.endFrame = ctx.qp->info.samples / QOA_FRAME_LEN;
    }
}

void loop(AudioContext& ctx)
{
    if (!ctx.isLoopingEnabled)
    {
        return;
    }

    if (getFrame(ctx) >= ctx.endFrame)
    {
        // rewind to start time
        seekFrame(ctx, ctx.startFrame);
    }
}

void rewind(AudioContext& ctx)
{
    if (!ctx.qp || !ctx.qp->file)
    {
        return;
    }

    fseek(ctx.qp->file, ctx.qp->firstFramePos, SEEK_SET);
    ctx.qp->samplePos = 0;
    ctx.qp->sampleDataLen = 0;
    ctx.qp->sampleDataPos = 0;
}

uint32_t decodeFrame(AudioContext& ctx)
{
    if (!ctx.qp || !ctx.qp->file || !ctx.qp->buffer || !ctx.qp->sampleData)
    {
        return 0;
    }

    ctx.qp->bufferLen = fread(ctx.qp->buffer, 1, qoa_max_frame_size(&ctx.qp->info), ctx.qp->file);

    uint32_t frame_len;
    qoa_decode_frame(ctx.qp->buffer, ctx.qp->bufferLen, &ctx.qp->info, ctx.qp->sampleData, &frame_len);
    ctx.qp->sampleDataPos = 0;
    ctx.qp->sampleDataLen = frame_len;
    return frame_len;
}

uint32_t decode(AudioContext& ctx, short* sample_data, int num_samples)
{
    if (!ctx.qp || !sample_data)
    {
        return 0;
    }

    int src_index = ctx.qp->sampleDataPos * ctx.qp->info.channels;
    int dst_index = 0;
    for (int i = 0; i < num_samples; i++)
    {
        // do we have to decode more samples?
        if (ctx.qp->sampleDataLen - ctx.qp->sampleDataPos == 0)
        {
            // loop audio section
            loop(ctx);

            // decode audio
            if (!decodeFrame(ctx))
            {
                // loop to the beginning if audio is finished
                rewind(ctx);
                if (!decodeFrame(ctx))
                {
                    const int remaining = (num_samples - i) * static_cast<int>(ctx.qp->info.channels);
                    std::memset(&sample_data[dst_index], 0, static_cast<size_t>(remaining) * sizeof(short));
                    return static_cast<uint32_t>(num_samples);
                }
            }
            src_index = 0;
        }

        // write raw 16-bit PCM samples in interleaved channel order
        for (int c = 0; c < (int)ctx.qp->info.channels; c++)
        {
            sample_data[dst_index++] = ctx.qp->sampleData[src_index++];
        }
        ctx.qp->sampleDataPos++;
        ctx.qp->samplePos++;
    }
    return num_samples;
}

mm_word processStream(AudioContext& ctx, mm_word length, mm_addr dest, mm_stream_formats format)
{
    if (!ctx.qp)
    {
        return 0;
    }

    if (((ctx.qp->info.channels == 1) && (format != MM_STREAM_16BIT_MONO)) ||
        ((ctx.qp->info.channels == 2) && (format != MM_STREAM_16BIT_STEREO)))
    {
        logMessage(LogSeverity::FATAL,
                   "Audio format from the current audio track does not match the original audio format");
    }

    uint32_t decoded = decode(ctx, (short*)dest, length);
    return decoded;
}

mm_word audioCallback(mm_word length, mm_addr dest, mm_stream_formats format)
{
    if (activeAudioContext == nullptr)
    {
        return 0;
    }
    return processStream(*activeAudioContext, length, dest, format);
}
} // namespace

AudioContext::~AudioContext()
{
    if (isAudioRegistered)
    {
        mmStreamClose();
        isAudioRegistered = false;
    }

    if (qp)
    {
        if (qp->file)
        {
            fclose(qp->file);
            qp->file = nullptr;
        }
        free(qp);
        qp = nullptr;
    }

    if (activeAudioContext == this)
    {
        activeAudioContext = nullptr;
    }
}

void audioSystem(entt::registry& registry)
{
    if (!registry.ctx().contains<AudioContext>())
    {
        return;
    }
    auto& ctx = registry.ctx().get<AudioContext>();
    if (ctx.isAudioRegistered)
    {
        mmStreamUpdate();
    }
}

namespace aegis::audio
{
void init(entt::registry& registry, mm_addr soundbankBin)
{
    auto& ctx = getAudioContext(registry);
    activeAudioContext = &ctx;

    // initialize maxmod (for sfx or audio streaming)
    if (soundbankBin != nullptr)
    {
        mmInitDefaultMem(soundbankBin);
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
    ctx.isAudioRegistered = false;
}

void shutdown(entt::registry& registry)
{
    stopAudio(registry);
    activeAudioContext = nullptr;
}

ae::q20_12_t getDuration(entt::registry& registry)
{
    auto& ctx = getAudioContext(registry);
    if (!ctx.qp || ctx.qp->info.samplerate == 0)
    {
        logMessage(LogSeverity::WARNING, "Called with null or invalid audio stream");
        return ae::q20_12_t{0};
    }
    const int32_t raw =
        static_cast<int32_t>((static_cast<int64_t>(ctx.qp->info.samples) << 12) / ctx.qp->info.samplerate);
    return ae::q20_12_t::from_raw_value(raw);
}

ae::q20_12_t getTime(entt::registry& registry)
{
    auto& ctx = getAudioContext(registry);
    if (!ctx.qp || ctx.qp->info.samplerate == 0)
    {
        return ae::q20_12_t{0};
    }
    const int32_t raw = static_cast<int32_t>((static_cast<int64_t>(ctx.qp->samplePos) << 12) / ctx.qp->info.samplerate);
    return ae::q20_12_t::from_raw_value(raw);
}

void registerAudio(entt::registry& registry, std::string path, ae::q20_12_t loopStartTime, ae::q20_12_t loopEndTime)
{
    auto& ctx = getAudioContext(registry);
    activeAudioContext = &ctx;

    if (ctx.isAudioRegistered || ctx.qp)
    {
        stopAudio(registry);
    }

    // open header
    FILE* file = fopen(path.c_str(), "rb");
    if (!file)
    {
        logMessage(LogSeverity::WARNING, "Failed to open audio file: " + path);
        return;
    }

    // read header
    uint8_t header[QOA_MIN_FILESIZE];
    int read = fread(header, QOA_MIN_FILESIZE, 1, file);
    if (!read)
    {
        logMessage(LogSeverity::ERROR, "Failed to read QOA header from: " + path);
        fclose(file);
        return;
    }

    // decode header
    qoa_desc qoa;
    uint32_t firstFramePos = qoa_decode_header(header, QOA_MIN_FILESIZE, &qoa);
    if (!firstFramePos)
    {
        logMessage(LogSeverity::ERROR, "Failed to decode QOA header from: " + path);
        fclose(file);
        return;
    }

    // rewind file back to beginning of the first frame
    fseek(file, firstFramePos, SEEK_SET);

    // allocate one chunk of memory for the qoaplay_desc struct, the sample data
    // for one frame and a buffer to hold one frame of encoded data.
    uint32_t bufferSize = qoa_max_frame_size(&qoa);
    constexpr uint32_t sampleAlign = alignof(short) < 4 ? 4 : alignof(short);
    uint32_t alignedBufferSize = (bufferSize + (sampleAlign - 1)) & ~(sampleAlign - 1);
    uint32_t sampleDataSize = qoa.channels * QOA_FRAME_LEN * sizeof(short) * 2;

    ctx.qp = (qoaplay_desc*)malloc(sizeof(qoaplay_desc) + alignedBufferSize + sampleDataSize);
    if (!ctx.qp)
    {
        logMessage(LogSeverity::ERROR, "Failed to allocate memory for QOA player: " + path);
        fclose(file);
        return;
    }
    memset(ctx.qp, 0, sizeof(qoaplay_desc));

    // set qoaplay_desc values
    ctx.qp->firstFramePos = firstFramePos;
    ctx.qp->file = file;
    ctx.qp->buffer = ((uint8_t*)ctx.qp) + sizeof(qoaplay_desc);
    ctx.qp->sampleData = (short*)(((uint8_t*)ctx.qp) + sizeof(qoaplay_desc) + alignedBufferSize);

    ctx.qp->info.channels = qoa.channels;
    ctx.qp->info.samplerate = qoa.samplerate;
    ctx.qp->info.samples = qoa.samples;

    // set loop
    setLoop(ctx, loopStartTime, loopEndTime);

    // setup maxmod audio
    mm_stream stream;
    stream.sampling_rate = qoa.samplerate;
    stream.buffer_length = bufferSize;
    stream.callback = audioCallback;
    stream.format = (qoa.channels == 1) ? MM_STREAM_16BIT_MONO : MM_STREAM_16BIT_STEREO;
    stream.timer = MM_TIMER0;
    stream.manual = true;

    mmStreamOpen(&stream);
    mmPause();
    ctx.isAudioRegistered = true;
}

void playAudio()
{
    mmResume();
}

void pauseAudio()
{
    mmPause();
}

void stopAudio(entt::registry& registry)
{
    auto& ctx = getAudioContext(registry);
    if (ctx.isAudioRegistered)
    {
        mmStreamClose();
        ctx.isAudioRegistered = false;
    }

    if (ctx.qp)
    {
        if (ctx.qp->file)
        {
            fclose(ctx.qp->file);
            ctx.qp->file = nullptr;
        }

        free(ctx.qp);
        ctx.qp = nullptr;
    }

    ctx.isLoopingEnabled = false;
    ctx.startFrame = 0;
    ctx.endFrame = 0;
}

void registerSFX(SFXId sfx)
{
    if (activeAudioContext != nullptr)
    {
        for (SFXId existing : activeAudioContext->loadedSfx)
        {
            if (existing == sfx)
            {
                return;
            }
        }
        if (!activeAudioContext->loadedSfx.full())
        {
            activeAudioContext->loadedSfx.push_back(sfx);
        }
    }
    mmLoadEffect((int)sfx);
}

void playSFX(SFXId sfx, int volume, int panning)
{
    mmEffectCancelAll();
    mm_sound_effect effect{};
    effect.id = (int)sfx;
    effect.rate = (int)(1.0f * (1 << 10));
    effect.handle = 0;
    effect.volume = static_cast<mm_byte>(volume);
    effect.panning = static_cast<mm_byte>(panning);
    mm_sfxhand handle = mmEffectEx(&effect);
    if (handle != 0)
    {
        mmEffectRelease(handle);
    }
}

void stopSFX()
{
    mmEffectCancelAll();
}
} // namespace aegis::audio
