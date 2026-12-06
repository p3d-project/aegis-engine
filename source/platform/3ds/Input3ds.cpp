/**
 * @file    Input3ds.cpp
 * @brief   Native Nintendo 3DS (libctru hid) implementation of aegis::hal::Input.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Input.hpp"
#include "platform/3ds/CtrInternal.hpp"

#include <algorithm>

namespace aegis::hal
{
namespace
{
uint32_t gKeysDown = 0;
uint32_t gKeysHeld = 0;
TouchPoint gTouch{};

uint32_t mapCtrKeys(u32 k)
{
    uint32_t mask = 0;
    if (k & KEY_A)
        mask |= Key::A;
    if (k & KEY_B)
        mask |= Key::B;
    if (k & KEY_SELECT)
        mask |= Key::SELECT;
    if (k & KEY_START)
        mask |= Key::START;
    if (k & (KEY_DRIGHT | KEY_CPAD_RIGHT))
        mask |= Key::RIGHT;
    if (k & (KEY_DLEFT | KEY_CPAD_LEFT))
        mask |= Key::LEFT;
    if (k & (KEY_DUP | KEY_CPAD_UP))
        mask |= Key::UP;
    if (k & (KEY_DDOWN | KEY_CPAD_DOWN))
        mask |= Key::DOWN;
    if (k & KEY_R)
        mask |= Key::R;
    if (k & KEY_L)
        mask |= Key::L;
    if (k & KEY_X)
        mask |= Key::X;
    if (k & KEY_Y)
        mask |= Key::Y;
    if (k & KEY_TOUCH)
        mask |= Key::TOUCH;
    return mask;
}
} // namespace

void pollInput()
{
    hidScanInput();
    gKeysDown = mapCtrKeys(hidKeysDown());
    gKeysHeld = mapCtrKeys(hidKeysHeld());

    if (hidKeysHeld() & KEY_TOUCH)
    {
        touchPosition tp{};
        hidTouchRead(&tp);
        // Bottom DS 256x192 screen is centered on the 320x240 3DS touch screen at (32, 24).
        constexpr int kOffX = (ctr::kBotWidth - ctr::kScreenWidth) / 2;
        constexpr int kOffY = (ctr::kBotHeight - ctr::kScreenHeight) / 2;
        const int dsX = std::clamp<int>(static_cast<int>(tp.px) - kOffX, 0, ctr::kScreenWidth - 1);
        const int dsY = std::clamp<int>(static_cast<int>(tp.py) - kOffY, 0, ctr::kScreenHeight - 1);
        gTouch.x = static_cast<uint16_t>(dsX);
        gTouch.y = static_cast<uint16_t>(dsY);
        gTouch.pressed = true;
    }
    else
    {
        gTouch.pressed = false;
    }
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

} // namespace aegis::hal
