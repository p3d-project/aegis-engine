/**
 * @file SFXComponent.hpp
 * @brief Orchestrates sfx
 * @author Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include "systems/AudioSystem.hpp"
#include "types/AudioTypes.hpp"
#include <string>

class SFXComponent
{
  public:
    bool active = false;

    void init()
    {
    }

    /**
     * @brief Automatically stops all SFX audio from playing
     */
    void destroy();

    void update(ae::q20_12_t /*dt*/)
    {
    }

    /**
     * @brief Register the SFX to use
     *
     * @note Multiple SFXs can be registered at once
     *
     * @param sfx the SFX to register
     */
    void registerSFX(SFXId sfx);

    /**
     * @brief Play the specified SFX, if registered
     *
     * @param sfx the SFX to play
     * @param volume the volume of the SFX. Range is from 0-127
     * @param panning the direction to play the sound effect (left to right). The range is 0-127 (64 plays both left and right equally)
     */
    void playSFX(SFXId sfx, int volume = 127, int panning = 64);

    /**
     * @brief Stops all SFX audio from playing
     */
    void stopSFX();
};
