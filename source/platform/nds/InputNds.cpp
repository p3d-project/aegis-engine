/**
 * @file    InputNds.cpp
 * @brief   Nintendo DS (BlocksDS) implementation of aegis::hal::Input.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Input.hpp"

#include <nds.h>

namespace aegis::hal
{
namespace
{
uint32_t gKeysDown = 0;
uint32_t gKeysHeld = 0;
} // namespace

void pollInput()
{
    scanKeys();
    gKeysDown = static_cast<uint32_t>(::keysDown());
    gKeysHeld = static_cast<uint32_t>(::keysHeld());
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
    touchPosition tp{};
    touchRead(&tp);
    TouchPoint out{};
    out.px = static_cast<int16_t>(tp.px);
    out.py = static_cast<int16_t>(tp.py);
    out.active = (gKeysHeld & keyBit(Key::TOUCH)) != 0 || (gKeysDown & keyBit(Key::TOUCH)) != 0;
    return out;
}

void setSyntheticInput(uint32_t, uint32_t, TouchPoint)
{
}

} // namespace aegis::hal
