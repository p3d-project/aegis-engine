/**
 * @file    Keyboard.cpp
 * @brief   Implements the Nintendo DS touchscreen QWERTY keyboard evaluator.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Keyboard.hpp"
#include <string>

int OnScreenKeyboard::evaluateInput(const aegis::hal::TouchPoint* touch)
{
    if (touch == nullptr)
    {
        return 0;
    }

    for (KeyRow& row : keyboardRows)
    {
        if (touch->py >= row.topY && touch->py <= row.bottomY)
        {
            char c = row.checkRow(touch->px);
            if (c == static_cast<char>(KEYCODES::CAPSLOCK))
            {
                isCapsLock = !isCapsLock;
                return static_cast<char>(
                    KEYCODES::CAPSLOCK); // currently returning this so the screen image can be changed
            }
            else if (c == static_cast<char>(KEYCODES::SHIFT))
            {
                isShift = !isShift;
                return static_cast<int>(KEYCODES::SHIFT);
            }
            if (isShift)
            {
                c = toupper(c);
                isShift = false;
            }
            else if (isCapsLock)
            {
                c = toupper(c);
            }
            return c;
        }
    }
    return 0;
}

void OnScreenKeyboard::reset()
{
    isShift = false;
    isCapsLock = false;
}
