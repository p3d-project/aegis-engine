/**
 * @file    Keyboard.cpp
 * @brief   Implements the Nintendo DS touchscreen keyboard evaluator.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Keyboard.hpp"
#include <cctype>

void OnScreenKeyboard::configure(const Types::KeyboardLayoutDef* layout)
{
    rows.clear();
    reset();

    if (layout == nullptr || layout->rows() == nullptr)
    {
        return;
    }

    for (const Types::KeyboardRowDef* fbRow : *layout->rows())
    {
        if (fbRow == nullptr)
        {
            continue;
        }
        if (rows.full())
        {
            break;
        }

        KeyRow row{};
        row.topY = fbRow->y0();
        row.bottomY = fbRow->y1();

        if (fbRow->keys() != nullptr)
        {
            for (const Types::KeyboardKeyDef* fbKey : *fbRow->keys())
            {
                if (fbKey == nullptr)
                {
                    continue;
                }
                if (row.keys.full())
                {
                    break;
                }
                row.keys.push_back(Key{fbKey->x0(), fbKey->x1(), static_cast<char>(fbKey->code())});
            }
        }

        rows.push_back(row);
    }
}

int OnScreenKeyboard::evaluateInput(const aegis::hal::TouchPoint* touch)
{
    if (touch == nullptr || rows.empty())
    {
        return static_cast<int>(KeyboardAction::NONE);
    }

    for (const KeyRow& row : rows)
    {
        if (touch->py >= row.topY && touch->py <= row.bottomY)
        {
            char c = row.checkRow(touch->px);
            if (c == static_cast<char>(KeyboardAction::NONE))
            {
                return static_cast<int>(KeyboardAction::NONE);
            }
            if (c == static_cast<char>(KeyboardAction::CAPS_LOCK))
            {
                isCapsLock = !isCapsLock;
                return static_cast<int>(KeyboardAction::CAPS_LOCK);
            }
            if (c == static_cast<char>(KeyboardAction::SHIFT))
            {
                isShift = !isShift;
                return static_cast<int>(KeyboardAction::SHIFT);
            }
            if (c == static_cast<char>(KeyboardAction::BACKSPACE) || c == static_cast<char>(KeyboardAction::LEFT) ||
                c == static_cast<char>(KeyboardAction::RIGHT) || c == static_cast<char>(KeyboardAction::CONFIRM))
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
    return static_cast<int>(KeyboardAction::NONE);
}

void OnScreenKeyboard::reset()
{
    isShift = false;
    isCapsLock = false;
}
