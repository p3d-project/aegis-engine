/**
 * @file    Input.hpp
 * @brief   Platform-independent button bitmask and touchscreen input HAL.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstdint>

namespace aegis::hal
{

/**
 * @brief Engine button bitmask flags matching Nintendo DS hardware bit positions.
 */
enum class Key : uint32_t
{
    NONE = 0,
    A = 1u << 0,
    B = 1u << 1,
    SELECT = 1u << 2,
    START = 1u << 3,
    RIGHT = 1u << 4,
    LEFT = 1u << 5,
    UP = 1u << 6,
    DOWN = 1u << 7,
    R = 1u << 8,
    L = 1u << 9,
    X = 1u << 10,
    Y = 1u << 11,
    TOUCH = 1u << 12,
};

/**
 * @brief Converts a Key enumerator to its raw 32-bit bitmask value.
 * @param key Key enumerator.
 * @return Raw uint32_t bitmask.
 */
constexpr uint32_t keyBit(Key key)
{
    return static_cast<uint32_t>(key);
}

/**
 * @brief Touchscreen coordinate in bottom-screen pixel space (0..255, 0..191).
 */
struct TouchPoint
{
    int16_t px = 0;      ///< Horizontal pixel coordinate on the sub/bottom screen.
    int16_t py = 0;      ///< Vertical pixel coordinate on the sub/bottom screen.
    bool active = false; ///< True while touch/mouse is pressed inside the sub screen.
};

/**
 * @brief Polls platform input state once per frame.
 */
void pollInput();

/**
 * @brief Returns bitmask of keys newly pressed on the current frame.
 * @return Bitmask of Key values.
 */
uint32_t keysDown();

/**
 * @brief Returns bitmask of keys currently held on the current frame.
 * @return Bitmask of Key values.
 */
uint32_t keysHeld();

/**
 * @brief Reads the latest touchscreen position on the sub/bottom screen.
 * @return Current TouchPoint state.
 */
TouchPoint readTouch();

/**
 * @brief Injects synthetic input state for host unit tests (no-op on NDS/SDL3).
 * @param downMask Synthetic keysDown bitmask.
 * @param heldMask Synthetic keysHeld bitmask.
 * @param touch Synthetic TouchPoint state.
 */
void setSyntheticInput(uint32_t downMask, uint32_t heldMask, TouchPoint touch = {});

} // namespace aegis::hal
