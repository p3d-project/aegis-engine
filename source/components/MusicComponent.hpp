/**
 * @file MusicComponent.hpp
 * @brief Orchestrates music
 * @author Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include "systems/AudioSystem.hpp"
#include "types/types.hpp"
#include <entt/entt.hpp>
#include <string>

class MusicComponent
{
  public:
    bool active = false;

    void init()
    {
    }

    /**
     * @brief Automatically deregisters the currently registered music, if any
     */
    void destroy(entt::registry& registry);

    void update(ae::q20_12_t /*dt*/)
    {
    }

    /**
     * @brief Sets up the music track to play
     *
     * @note Can only register one music track
     *
     * @param registry the ECS registry owning AudioContext
     * @param filename track filename (without base path or .qoa extension)
     * @param loopStartTime loop start time in seconds
     * @param loopEndTime loop end time in seconds (-1 for end of track)
     */
    void registerMusic(entt::registry& registry,
                       const std::string& filename,
                       ae::q20_12_t loopStartTime = ae::q20_12_t{0},
                       ae::q20_12_t loopEndTime = ae::q20_12_t{-1});

    /**
     * @brief Play the registered song if currently paused
     */
    void playMusic();

    /**
     * @brief Pause the registered song if currently playing
     */
    void pauseMusic();

    /**
     * @brief Deregister the currently registered music
     */
    void stopMusic(entt::registry& registry);
};
