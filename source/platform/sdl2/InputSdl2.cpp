/**
 * @file    InputSdl2.cpp
 * @brief   Native PC (SDL2 keyboard & mouse-touch) implementation of aegis::hal::Input.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Input.hpp"
#include "platform/sdl2/Sdl2Internal.hpp"

#include <algorithm>

namespace aegis::hal
{
namespace
{
uint32_t gLiveHeld = 0;
uint32_t gPrevHeld = 0;
uint32_t gCurDown = 0;
uint32_t gCurHeld = 0;
TouchPoint gTouch{};

uint32_t mapKeycode(SDL_Keycode sym)
{
    switch (sym)
    {
    case SDLK_z:
    case SDLK_SPACE:
        return keyBit(Key::A);
    case SDLK_x:
    case SDLK_BACKSPACE:
    case SDLK_ESCAPE:
        return keyBit(Key::B);
    case SDLK_s:
        return keyBit(Key::X);
    case SDLK_a:
        return keyBit(Key::Y);
    case SDLK_q:
        return keyBit(Key::L);
    case SDLK_e:
        return keyBit(Key::R);
    case SDLK_RETURN:
    case SDLK_p:
        return keyBit(Key::START);
    case SDLK_TAB:
        return keyBit(Key::SELECT);
    case SDLK_UP:
    case SDLK_w:
        return keyBit(Key::UP);
    case SDLK_DOWN:
    case SDLK_k:
        return keyBit(Key::DOWN);
    case SDLK_LEFT:
    case SDLK_j:
        return keyBit(Key::LEFT);
    case SDLK_RIGHT:
    case SDLK_l:
        return keyBit(Key::RIGHT);
    default:
        return 0;
    }
}

void updateTouchFromMouse(int mouseX, int mouseY, int windowW, int windowH, bool pressed)
{
    if (!pressed || windowW <= 0 || windowH <= 0)
    {
        gTouch.active = false;
        gLiveHeld &= ~keyBit(Key::TOUCH);
        return;
    }

    const int halfH = windowH / 2;
    if (mouseY >= halfH && halfH > 0)
    {
        const int px = (mouseX * sdl2::kScreenWidth) / windowW;
        const int py = ((mouseY - halfH) * sdl2::kScreenHeight) / halfH;
        gTouch.px = static_cast<int16_t>(std::clamp(px, 0, sdl2::kScreenWidth - 1));
        gTouch.py = static_cast<int16_t>(std::clamp(py, 0, sdl2::kScreenHeight - 1));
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

namespace sdl2
{
void handleInputEvent(const SDL_Event& event, int windowW, int windowH)
{
    switch (event.type)
    {
    case SDL_KEYDOWN:
        if (event.key.repeat == 0)
        {
            gLiveHeld |= mapKeycode(event.key.keysym.sym);
        }
        break;
    case SDL_KEYUP:
        gLiveHeld &= ~mapKeycode(event.key.keysym.sym);
        break;
    case SDL_MOUSEBUTTONDOWN:
        if (event.button.button == SDL_BUTTON_LEFT)
        {
            updateTouchFromMouse(event.button.x, event.button.y, windowW, windowH, true);
        }
        break;
    case SDL_MOUSEMOTION:
        if ((event.motion.state & SDL_BUTTON_LMASK) != 0)
        {
            updateTouchFromMouse(event.motion.x, event.motion.y, windowW, windowH, true);
        }
        break;
    case SDL_MOUSEBUTTONUP:
        if (event.button.button == SDL_BUTTON_LEFT)
        {
            updateTouchFromMouse(event.button.x, event.button.y, windowW, windowH, false);
        }
        break;
    default:
        break;
    }
}
} // namespace sdl2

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
