/**
 * @file    InputSdl3.cpp
 * @brief   Multi-platform SDL3 keyboard, mouse, touch, and gamepad implementation of aegis::hal::Input.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Input.hpp"
#include "platform/sdl3/Sdl3Internal.hpp"

#include <algorithm>
#include <vector>

namespace aegis::hal
{
namespace
{
struct HeldScancode
{
    SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN;
    uint32_t bit = 0;
};

struct HeldGamepadButton
{
    SDL_JoystickID which = 0;
    uint8_t button = 0;
    uint32_t bit = 0;
};

uint32_t gLiveHeld = 0;
uint32_t gPendingDown = 0;
uint32_t gPrevHeld = 0;
uint32_t gCurDown = 0;
uint32_t gCurHeld = 0;
TouchPoint gTouch{};
std::vector<SDL_Gamepad*> gGamepads;
std::vector<HeldScancode> gHeldKeys;
std::vector<HeldGamepadButton> gHeldGamepadButtons;

void recomputeLiveHeld()
{
    uint32_t mask = 0;
    for (const auto& entry : gHeldKeys)
    {
        mask |= entry.bit;
    }
    for (const auto& entry : gHeldGamepadButtons)
    {
        mask |= entry.bit;
    }
    if (gTouch.active)
    {
        mask |= keyBit(Key::TOUCH);
    }
    gLiveHeld = mask;
}

uint32_t mapKeycode(SDL_Keycode sym)
{
    switch (sym)
    {
    case SDLK_Z:
    case SDLK_SPACE:
        return keyBit(Key::A);
    case SDLK_X:
    case SDLK_BACKSPACE:
    case SDLK_ESCAPE:
        return keyBit(Key::B);
    case SDLK_S:
        return keyBit(Key::X);
    case SDLK_A:
        return keyBit(Key::Y);
    case SDLK_Q:
        return keyBit(Key::L);
    case SDLK_E:
        return keyBit(Key::R);
    case SDLK_RETURN:
    case SDLK_P:
        return keyBit(Key::START);
    case SDLK_TAB:
        return keyBit(Key::SELECT);
    case SDLK_UP:
    case SDLK_W:
        return keyBit(Key::UP);
    case SDLK_DOWN:
    case SDLK_K:
        return keyBit(Key::DOWN);
    case SDLK_LEFT:
    case SDLK_J:
        return keyBit(Key::LEFT);
    case SDLK_RIGHT:
    case SDLK_L:
        return keyBit(Key::RIGHT);
    default:
        return 0;
    }
}

uint32_t mapGamepadButton(uint8_t btn)
{
    switch (btn)
    {
    case SDL_GAMEPAD_BUTTON_SOUTH:
    case SDL_GAMEPAD_BUTTON_EAST:
        return (btn == SDL_GAMEPAD_BUTTON_EAST) ? keyBit(Key::A) : keyBit(Key::B);
    case SDL_GAMEPAD_BUTTON_NORTH:
        return keyBit(Key::X);
    case SDL_GAMEPAD_BUTTON_WEST:
        return keyBit(Key::Y);
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return keyBit(Key::L);
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return keyBit(Key::R);
    case SDL_GAMEPAD_BUTTON_START:
        return keyBit(Key::START);
    case SDL_GAMEPAD_BUTTON_BACK:
        return keyBit(Key::SELECT);
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        return keyBit(Key::UP);
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        return keyBit(Key::DOWN);
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        return keyBit(Key::LEFT);
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return keyBit(Key::RIGHT);
    default:
        return 0;
    }
}

void updateTouchNormalized(
    float normX, float normY, bool pressed, bool isNewPress = false, int windowW = 0, int windowH = 0)
{
    if (!pressed)
    {
        gTouch.active = false;
        recomputeLiveHeld();
        return;
    }

    float u = normX;
    float v = normY;
    if (windowW > 0 && windowH > 0)
    {
        int vpX = 0;
        int vpY = 0;
        int vpW = 0;
        int vpH = 0;
        sdl3::computeLetterboxViewport(windowW, windowH, vpX, vpY, vpW, vpH);
        if (vpW > 0 && vpH > 0)
        {
            u = (normX * static_cast<float>(windowW) - static_cast<float>(vpX)) / static_cast<float>(vpW);
            v = (normY * static_cast<float>(windowH) - static_cast<float>(vpY)) / static_cast<float>(vpH);
        }
    }

    if (u >= 0.0f && u <= 1.0f && v >= 0.5f && v <= 1.0f)
    {
        const int px = static_cast<int>(u * static_cast<float>(sdl3::kScreenWidth));
        const int py = static_cast<int>(((v - 0.5f) * 2.0f) * static_cast<float>(sdl3::kScreenHeight));
        gTouch.px = static_cast<int16_t>(std::clamp(px, 0, sdl3::kScreenWidth - 1));
        gTouch.py = static_cast<int16_t>(std::clamp(py, 0, sdl3::kScreenHeight - 1));
        gTouch.active = true;
        recomputeLiveHeld();
        if (isNewPress)
        {
            gPendingDown |= keyBit(Key::TOUCH);
        }
    }
    else
    {
        gTouch.active = false;
        recomputeLiveHeld();
    }
}
} // namespace

namespace sdl3
{
void initInputSdl3()
{
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (ids != nullptr)
    {
        for (int i = 0; i < count; ++i)
        {
            if (SDL_Gamepad* pad = SDL_OpenGamepad(ids[i]))
            {
                gGamepads.push_back(pad);
            }
        }
        SDL_free(ids);
    }
}

void shutdownInputSdl3()
{
    for (SDL_Gamepad* pad : gGamepads)
    {
        SDL_CloseGamepad(pad);
    }
    gGamepads.clear();
    gHeldKeys.clear();
    gHeldGamepadButtons.clear();
    gTouch = TouchPoint{};
    gLiveHeld = 0;
    gPendingDown = 0;
}

void handleInputEvent(const SDL_Event& event, int windowW, int windowH)
{
    switch (event.type)
    {
    case SDL_EVENT_KEY_DOWN:
        resumeAudioOnGesture();
        if (!event.key.repeat)
        {
            const uint32_t bit = mapKeycode(event.key.key);
            if (bit != 0)
            {
                bool found = false;
                for (auto& entry : gHeldKeys)
                {
                    if (entry.scancode == event.key.scancode)
                    {
                        entry.bit = bit;
                        found = true;
                        break;
                    }
                }
                if (!found)
                {
                    gHeldKeys.push_back(HeldScancode{event.key.scancode, bit});
                }
                gPendingDown |= bit;
                recomputeLiveHeld();
            }
        }
        break;
    case SDL_EVENT_KEY_UP:
        std::erase_if(gHeldKeys, [&](const HeldScancode& entry) { return entry.scancode == event.key.scancode; });
        recomputeLiveHeld();
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        gHeldKeys.clear();
        gTouch.active = false;
        recomputeLiveHeld();
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
    {
        bool alreadyOpen = false;
        for (SDL_Gamepad* existing : gGamepads)
        {
            if (SDL_GetGamepadID(existing) == event.gdevice.which)
            {
                alreadyOpen = true;
                break;
            }
        }
        if (!alreadyOpen)
        {
            if (SDL_Gamepad* pad = SDL_OpenGamepad(event.gdevice.which))
            {
                gGamepads.push_back(pad);
            }
        }
        break;
    }
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (auto it = gGamepads.begin(); it != gGamepads.end(); ++it)
        {
            if (SDL_GetGamepadID(*it) == event.gdevice.which)
            {
                SDL_CloseGamepad(*it);
                gGamepads.erase(it);
                break;
            }
        }
        std::erase_if(gHeldGamepadButtons,
                      [&](const HeldGamepadButton& entry) { return entry.which == event.gdevice.which; });
        recomputeLiveHeld();
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    {
        resumeAudioOnGesture();
        const uint32_t bit = mapGamepadButton(event.gbutton.button);
        if (bit != 0)
        {
            bool found = false;
            for (auto& entry : gHeldGamepadButtons)
            {
                if (entry.which == event.gbutton.which && entry.button == event.gbutton.button)
                {
                    entry.bit = bit;
                    found = true;
                    break;
                }
            }
            if (!found)
            {
                gHeldGamepadButtons.push_back(HeldGamepadButton{event.gbutton.which, event.gbutton.button, bit});
            }
            gPendingDown |= bit;
            recomputeLiveHeld();
        }
        break;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        std::erase_if(gHeldGamepadButtons,
                      [&](const HeldGamepadButton& entry)
                      { return entry.which == event.gbutton.which && entry.button == event.gbutton.button; });
        recomputeLiveHeld();
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        resumeAudioOnGesture();
        if (event.button.button == SDL_BUTTON_LEFT && windowW > 0 && windowH > 0)
        {
            updateTouchNormalized(event.button.x / static_cast<float>(windowW),
                                  event.button.y / static_cast<float>(windowH),
                                  true,
                                  true,
                                  windowW,
                                  windowH);
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if ((event.motion.state & SDL_BUTTON_LMASK) != 0 && windowW > 0 && windowH > 0)
        {
            updateTouchNormalized(event.motion.x / static_cast<float>(windowW),
                                  event.motion.y / static_cast<float>(windowH),
                                  true,
                                  false,
                                  windowW,
                                  windowH);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_LEFT)
        {
            updateTouchNormalized(0.0f, 0.0f, false);
        }
        break;
    case SDL_EVENT_FINGER_DOWN:
        resumeAudioOnGesture();
        updateTouchNormalized(event.tfinger.x, event.tfinger.y, true, true, windowW, windowH);
        break;
    case SDL_EVENT_FINGER_MOTION:
        updateTouchNormalized(event.tfinger.x, event.tfinger.y, true, false, windowW, windowH);
        break;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        updateTouchNormalized(0.0f, 0.0f, false);
        break;
    default:
        break;
    }
}
} // namespace sdl3

void pollInput()
{
    gCurDown = (gLiveHeld & ~gPrevHeld) | gPendingDown;
    gPendingDown = 0;
    gCurHeld = gLiveHeld;
    gPrevHeld = gLiveHeld;
}

uint32_t keysDown()
{
    return gCurDown;
}

uint32_t keysHeld()
{
    return gCurHeld;
}

TouchPoint readTouch()
{
    return gTouch;
}

void setSyntheticInput(uint32_t, uint32_t, TouchPoint)
{
}

} // namespace aegis::hal
