/**
 * @file    InputNull.cpp
 * @brief   Headless host-test implementation of aegis::hal::Input with synthetic input injection.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Input.hpp"

namespace aegis::hal
{
namespace
{
uint32_t gKeysDown = 0;
uint32_t gKeysHeld = 0;
TouchPoint gTouch{};
} // namespace

void pollInput()
{
}

uint32_t keysDown()
{
    return gKeysDown;
}

uint32_t keysHeld()
{
    return gKeysHeld;
}

TouchPoint readTouch()
{
    return gTouch;
}

void setSyntheticInput(uint32_t downMask, uint32_t heldMask, TouchPoint touch)
{
    gKeysDown = downMask;
    gKeysHeld = heldMask;
    gTouch = touch;
}

} // namespace aegis::hal
