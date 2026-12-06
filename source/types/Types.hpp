#pragma once

/**
 * @file    Types.hpp
 * @brief   Defines engine-wide types
 * @author  ...
 */

#pragma once
#include <fpm/fixed.hpp>
#define AE_ITCM_CODE __attribute__((section(".itcm"), long_call))

namespace aegis
{
// =============================================================================
// Core type aliases
// =============================================================================

/**
 * @brief Engine-wide general purpose fixed-point type (Q20.12 signed).
 */
using q20_12_t = fpm::fixed<std::int32_t, std::int64_t, 12>;

// =============================================================================
// Engine-wide default capacity limits
// =============================================================================
namespace EngineLimits
{
constexpr int maxUIWidgetChildren = 40;
} // namespace EngineLimits
} // namespace aegis

// alias for aegis
namespace ae = aegis;
