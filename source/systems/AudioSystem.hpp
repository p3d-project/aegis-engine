/**
 * @file AudioSystem.hpp
 * @brief ECS audio system and Maxmod QOA/SFX playback controls
 * @author Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include "types/AudioTypes.hpp"
#include "types/Types.hpp"
#include <entt/entt.hpp>
#include <etl/vector.h>
#include <maxmod9.h>
#include <string>

/**
 * @brief Runtime state for active QOA music streaming and loaded SFX.
 */
struct AudioContext
{
    AudioContext() = default;
    ~AudioContext();
    AudioContext(const AudioContext&) = delete;
    AudioContext& operator=(const AudioContext&) = delete;

    qoaplay_desc* qp = nullptr;
    bool isLoopingEnabled = false;
    bool isAudioRegistered = false;
    int startFrame = 0;
    int endFrame = 0;
    etl::vector<SFXId, 32> loadedSfx;
};

/**
 * @brief Per-frame ECS audio system: advances QOA streaming when active.
 */
void audioSystem(entt::registry& registry);

namespace aegis::audio
{
/**
 * @brief Initializes Maxmod and attaches an AudioContext to the registry.
 *
 * @param registry     the ECS registry owning AudioContext
 * @param soundbankBin optional Maxmod soundbank binary pointer (nullptr for streaming-only)
 */
void init(entt::registry& registry, mm_addr soundbankBin = nullptr);

/**
 * @brief Stops active audio streaming and detaches the active AudioContext.
 *
 * @param registry the ECS registry owning AudioContext
 */
void shutdown(entt::registry& registry);

/**
     * @brief Sets up the audio track to be played
     *
     * @param registry the ECS registry owning AudioContext
     * @param path the file path to the audio track
     * @param loopStartTime the loop start time in seconds
     * @param loopEndTime the loop end time in seconds
     */
void registerAudio(entt::registry& registry, std::string path, ae::q20_12_t loopStartTime, ae::q20_12_t loopEndTime);

/**
     * @brief Play the currently registered audio, if paused
     */
void playAudio();

/**
     * @brief Pause the currently registered audio, if playing
     */
void pauseAudio();

/**
     * @brief Deregister the currently registered audio
     *
     * @param registry the ECS registry owning AudioContext
     */
void stopAudio(entt::registry& registry);

/**
     * @brief Register the SFX to be played
     *
     * @param sfx the SFX to register
     */
void registerSFX(SFXId sfx);

/**
     * @brief Play the specified registered SFX
     *
     * @param sfx the SFX to play
     * @param volume the volume of the SFX. Range is from 0-255
     * @param panning the direction to play the sound effect (left to right). The range is 0-255 (128 plays both left and right equally)
     */
void playSFX(SFXId sfx, int volume, int panning);

/**
     * @brief Stop all currently playing SFXs
     */
void stopSFX();

/**
     * @brief Get the total duration of the audio
     *
     * @param registry the ECS registry owning AudioContext
     * @return ae::q20_12_t the duration in seconds
     */
ae::q20_12_t getDuration(entt::registry& registry); // unused

/**
     * @brief Get the current time of the audio
     *
     * @param registry the ECS registry owning AudioContext
     * @return ae::q20_12_t the time in seconds
     */
ae::q20_12_t getTime(entt::registry& registry);
} // namespace aegis::audio
