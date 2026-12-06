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
uint32_t gLiveHeld = 0;
uint32_t gPrevHeld = 0;
uint32_t gCurDown = 0;
uint32_t gCurHeld = 0;
TouchPoint gTouch{};
std::vector<SDL_Gamepad*> gGamepads;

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

void updateTouchNormalized(float normX, float normY, bool pressed)
{
    if (!pressed)
    {
        gTouch.active = false;
        gLiveHeld &= ~keyBit(Key::TOUCH);
        return;
    }

    if (normY >= 0.5f)
    {
        const int px = static_cast<int>(normX * static_cast<float>(sdl3::kScreenWidth));
        const int py = static_cast<int>(((normY - 0.5f) * 2.0f) * static_cast<float>(sdl3::kScreenHeight));
        gTouch.px = static_cast<int16_t>(std::clamp(px, 0, sdl3::kScreenWidth - 1));
        gTouch.py = static_cast<int16_t>(std::clamp(py, 0, sdl3::kScreenHeight - 1));
        gTouch.active = true;
        gLiveHeld |= keyBit(Key::TOUCH);
    }
    else
    {
        gTouch.active = false;
        gLiveHeld &= ~keyBit(Key::TOUCH);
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
}

void handleInputEvent(const SDL_Event& event, int windowW, int windowH)
{
    switch (event.type)
    {
    case SDL_EVENT_KEY_DOWN:
        resumeAudioOnGesture();
        if (!event.key.repeat)
        {
            gLiveHeld |= mapKeycode(event.key.key);
        }
        break;
    case SDL_EVENT_KEY_UP:
        gLiveHeld &= ~mapKeycode(event.key.key);
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        if (SDL_Gamepad* pad = SDL_OpenGamepad(event.gdevice.which))
        {
            gGamepads.push_back(pad);
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        gLiveHeld |= mapGamepadButton(event.gbutton.button);
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        gLiveHeld &= ~mapGamepadButton(event.gbutton.button);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        resumeAudioOnGesture();
        if (event.button.button == SDL_BUTTON_LEFT && windowW > 0 && windowH > 0)
        {
            updateTouchNormalized(
                event.button.x / static_cast<float>(windowW), event.button.y / static_cast<float>(windowH), true);
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if ((event.motion.state & SDL_BUTTON_LMASK) != 0 && windowW > 0 && windowH > 0)
        {
            updateTouchNormalized(
                event.motion.x / static_cast<float>(windowW), event.motion.y / static_cast<float>(windowH), true);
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
        [[fallthrough]];
    case SDL_EVENT_FINGER_MOTION:
#ifdef __3DS__
        updateTouchNormalized(event.tfinger.x, 0.5f + event.tfinger.y * 0.5f, true);
#else
        updateTouchNormalized(event.tfinger.x, event.tfinger.y, true);
#endif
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
    gCurDown = gLiveHeld & ~gPrevHeld;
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
