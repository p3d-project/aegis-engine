/**
 * @file    Audio.hpp
 * @brief   Platform-independent PCM audio streaming and sound effect playback HAL.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstdint>

namespace aegis::hal
{

/**
 * @brief Callback invoked by the audio backend to fill interleaved 16-bit PCM samples.
 * @param sampleFrames Number of sample frames requested (per channel).
 * @param destInterleaved Output buffer receiving sampleFrames * channels int16_t samples.
 * @param channels Number of channels (1 = mono, 2 = stereo).
 * @param userData Opaque pointer passed to openAudioStream().
 * @return Number of sample frames actually written.
 */
using AudioStreamCallback = uint32_t (*)(uint32_t sampleFrames,
                                         int16_t* destInterleaved,
                                         uint8_t channels,
                                         void* userData);

/**
 * @brief Initializes the platform audio hardware and optional soundbank data.
 * @param soundbankData Pointer to Maxmod soundbank binary on NDS, or nullptr on PC/Null.
 * @return True if audio initialized successfully.
 */
bool initAudio(const void* soundbankData);

/**
 * @brief Shuts down the audio backend and closes any active streams.
 */
void shutdownAudio();

/**
 * @brief Opens a streaming PCM output channel (used for QOA music or video audio).
 * @param sampleRate Playback sample rate in Hz.
 * @param channels Channel count (1 = mono, 2 = stereo).
 * @param bufferSamples Hardware ring-buffer length in sample frames.
 * @param callback PCM producer callback.
 * @param userData Opaque context pointer passed to callback.
 * @return True if the stream opened successfully.
 */
bool openAudioStream(
    uint32_t sampleRate, uint8_t channels, uint32_t bufferSamples, AudioStreamCallback callback, void* userData);

/**
 * @brief Pumps manual audio stream buffers (called once per frame or during SD slices).
 */
void updateAudioStream();

/**
 * @brief Pauses the active audio stream.
 */
void pauseAudioStream();

/**
 * @brief Resumes the active audio stream.
 */
void resumeAudioStream();

/**
 * @brief Closes the active audio stream.
 */
void closeAudioStream();

/**
 * @brief Preloads a sound effect by numeric ID.
 * @param sfxId Sound effect identifier.
 */
void loadSfx(uint16_t sfxId);

/**
 * @brief Plays a preloaded sound effect (cancelling prior SFX to match DS behavior).
 * @param sfxId Sound effect identifier.
 * @param volume Volume in range 0..255.
 * @param panning Stereo pan in range 0..255 (128 = center).
 */
void playSfx(uint16_t sfxId, uint8_t volume, uint8_t panning);

/**
 * @brief Stops all currently playing sound effects.
 */
void stopAllSfx();

} // namespace aegis::hal
