/**
 * @file    Keyboard.cpp
 * @brief   Implements the Nintendo DS touchscreen QWERTY keyboard evaluator.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Keyboard.hpp"
#include <cctype>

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
            if (c == 0)
            {
                return 0;
            }
            if (c == static_cast<char>(KEYCODES::CAPSLOCK))
            {
                isCapsLock = !isCapsLock;
                return static_cast<int>(
                    KEYCODES::CAPSLOCK); // currently returning this so the screen image can be changed
            }
            if (c == static_cast<char>(KEYCODES::SHIFT))
            {
                isShift = !isShift;
                return static_cast<int>(KEYCODES::SHIFT);
            }
            if (c == static_cast<char>(KEYCODES::BACKSPACE) || c == static_cast<char>(KEYCODES::LEFT) ||
                c == static_cast<char>(KEYCODES::RIGHT) || c == static_cast<char>(KEYCODES::CONFIRM))
            {
                return static_cast<unsigned char>(c);
            }
            if (isShift)
            {
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                isShift = false;
            }
            else if (isCapsLock)
            {
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            }
            return static_cast<unsigned char>(c);
        }
    }
    return 0;
}

void OnScreenKeyboard::reset()
{
    isShift = false;
    isCapsLock = false;
}
