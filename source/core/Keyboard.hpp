/**
 * @file Keyboard.hpp
 * @author Gregory Munro (ggmini)
 * @brief Acts as an onscreen keyboard and converts touch inputs into characters
 */

#pragma once

#include "hal/Input.hpp"
#include "uiTypes_generated.h"
#include <cstdint>
#include <etl/vector.h>

/**
 * @brief Collection of action codes for special keys on the on-screen keyboard.
 */
enum class KeyboardAction : uint8_t
{
    NONE = 0,
    SHIFT = 1,
    CAPS_LOCK = 2,
    BACKSPACE = 3,
    CONFIRM = 4,
    LEFT = 5,
    RIGHT = 6
};

/**
 * @brief Represents a single key on the keyboard. Stores x boundaries and the associated key code.
 * @note The key does not store Y values; check the corresponding KeyRow for this.
 */
struct Key
{
    int topX;
    int bottomX;

    char key;

    bool keyHit(int x) const
    {
        return x >= topX && x <= bottomX;
    }
};

/**
 * @brief Stores a row of keys on a keyboard and their associated y boundaries.
 */
struct KeyRow
{
    int topY;
    int bottomY;

    etl::vector<Key, 16> keys;

    char checkRow(int x) const
    {
        for (const Key& key : keys)
        {
            if (key.keyHit(x))
            {
                return key.key;
            }
        }
        return 0;
    }
};

/**
 * @brief On-Screen keyboard
 * @details Data-driven on-screen keyboard that converts touch inputs into characters or actions.
 */
class OnScreenKeyboard
{
  public:
    OnScreenKeyboard() = default;
    ~OnScreenKeyboard() = default;

    /**
     * @brief Populates keyboard rows and key hitboxes from a FlatBuffers layout definition.
     *
     * @param layout Pointer to the keyboard layout definition (nullptr clears all rows).
     */
    void configure(const Types::KeyboardLayoutDef* layout);

    /**
     * @brief Checks a touch input against the configured keyboard layout and returns the pressed character or action.
     *
     * @param touch The touch position input to evaluate.
     * @return int Character or KeyboardAction value corresponding to the touch input, or 0 if no key was hit.
     */
    int evaluateInput(const aegis::hal::TouchPoint* touch);

    /**
     * @brief Resets all modifier state (shift and caps lock) to defaults.
     */
    void reset();

  private:
    bool isCapsLock = false;
    bool isShift = false;

    etl::vector<KeyRow, 8> rows;
};
