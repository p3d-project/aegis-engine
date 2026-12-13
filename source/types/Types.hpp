/**
 * @file    Types.hpp
 * @brief   Defines engine-wide types
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include <fpm/fixed.hpp>

#ifdef __NDS__
#define AE_ITCM_CODE __attribute__((section(".itcm"), long_call))
#define AE_DTCM_DATA __attribute__((section(".dtcm")))
#else
#define AE_ITCM_CODE
#define AE_DTCM_DATA
#endif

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
