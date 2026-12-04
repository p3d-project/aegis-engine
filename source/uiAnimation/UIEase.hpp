/**
 * @file UIEase.hpp
 * @brief Easing mode alias for UI property animations.
 *
 * Maps onto MathManager::EaseMode so curves stay fixed-point and shared.
 * @author Oles Gedz (olesgedz)
 */

#pragma once

#include "utils/MathUtils.hpp"

/**
 * @brief Easing curves available to UI tweens.
 */
using UIEase = ae::math::EaseMode;
