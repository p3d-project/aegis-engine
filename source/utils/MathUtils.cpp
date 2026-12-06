/**
 * @file    MathUtils.cpp
 * @brief   Implements hardware-accelerated NDS and host fixed-point math utilities.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "MathUtils.hpp"
#include "core/Logger.hpp"
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace aegis::math
{

#ifdef __NDS__
ae::q20_12_t div(ae::q20_12_t num, ae::q20_12_t den)
{
    if (den.raw_value() == 0)
    {
        logMessage(LogSeverity::ERROR, "Division by zero");
        return ae::q20_12_t{0};
    }
    return ae::q20_12_t::from_raw_value(divf32(num.raw_value(), den.raw_value()));
}

ae::q20_12_t sqrt(ae::q20_12_t v)
{
    if (v.raw_value() < 0)
    {
        logMessage(LogSeverity::WARNING, "Square root of negative value");
        return ae::q20_12_t{0};
    }
    uint32_t raw = sqrtf32(static_cast<uint32_t>(v.raw_value()));
    return ae::q20_12_t::from_raw_value(static_cast<int32_t>(raw));
}

ae::q20_12_t mod(ae::q20_12_t num, ae::q20_12_t den)
{
    if (den.raw_value() == 0)
    {
        logMessage(LogSeverity::ERROR, "Modulo by zero");
        return ae::q20_12_t{0};
    }
    return ae::q20_12_t::from_raw_value(mod32(num.raw_value(), den.raw_value()));
}

ae::angle16_t radiansToAngle(ae::q20_12_t radians)
{
    return static_cast<ae::angle16_t>((static_cast<int64_t>(radians.raw_value()) * 5215) / 4096);
}

ae::angle16_t degreesToCyclicAngle(ae::q20_12_t degrees)
{
    return static_cast<ae::angle16_t>((static_cast<int64_t>(degrees.raw_value()) * DEGREES_IN_CIRCLE / 360) >> 12);
}

ae::q20_12_t angleToRadians(ae::angle16_t angle)
{
    int32_t raw_rad = (static_cast<int32_t>(angle) * 51472) >> 16;
    return ae::q20_12_t::from_raw_value(raw_rad);
}

ae::q4_12_t sin(ae::q20_12_t radians)
{
    return ae::q4_12_t::from_raw_value(sinLerp(radiansToAngle(radians)));
}

ae::q4_12_t sin(ae::angle16_t angle)
{
    return ae::q4_12_t::from_raw_value(sinLerp(angle));
}

ae::q4_12_t cos(ae::q20_12_t radians)
{
    return ae::q4_12_t::from_raw_value(cosLerp(radiansToAngle(radians)));
}

ae::q4_12_t cos(ae::angle16_t angle)
{
    return ae::q4_12_t::from_raw_value(cosLerp(angle));
}

ae::q20_12_t tan(ae::q20_12_t radians)
{
    return ae::q20_12_t::from_raw_value(tanLerp(radiansToAngle(radians)));
}

ae::angle16_t asin(ae::q4_12_t ratio)
{
    return asinLerp(ratio.raw_value());
}

ae::angle16_t acos(ae::q4_12_t ratio)
{
    return acosLerp(ratio.raw_value());
}

ae::q20_12_t dot(ae::q20_12_t x1, ae::q20_12_t y1, ae::q20_12_t z1, ae::q20_12_t x2, ae::q20_12_t y2, ae::q20_12_t z2)
{
    // libnds dotf32 handles the 64-bit accumulation internally and returns Q20.12
    int32_t vec1[3] = {x1.raw_value(), y1.raw_value(), z1.raw_value()};
    int32_t vec2[3] = {x2.raw_value(), y2.raw_value(), z2.raw_value()};
    return ae::q20_12_t::from_raw_value(dotf32(vec1, vec2));
}

ae::q20_12_t lengthSq(ae::q20_12_t x, ae::q20_12_t y, ae::q20_12_t z)
{
    return dot(x, y, z, x, y, z);
}

ae::q20_12_t length(ae::q20_12_t x, ae::q20_12_t y, ae::q20_12_t z)
{
    return ae::q20_12_t::from_raw_value(sqrtf32(lengthSq(x, y, z).raw_value()));
}

void normalize(ae::q20_12_t& x, ae::q20_12_t& y, ae::q20_12_t& z)
{
    int32_t vec[3] = {x.raw_value(), y.raw_value(), z.raw_value()};

    normalizef32(vec);

    x = ae::q20_12_t::from_raw_value(vec[0]);
    y = ae::q20_12_t::from_raw_value(vec[1]);
    z = ae::q20_12_t::from_raw_value(vec[2]);
}

ae::q20_12_t randFrac()
{
    uint32_t r = static_cast<uint32_t>(rand()) % 4096;
    return ae::q20_12_t::from_raw_value(static_cast<int32_t>(r));
}

ae::q20_12_t atan2(ae::q20_12_t y, ae::q20_12_t x)
{
    if (y.raw_value() == 0 && x.raw_value() == 0)
    {
        return ae::q20_12_t{0}; // undefined direction, avoid UB in atan2_f32
    }
    return ae::q20_12_t::from_raw_value(atan2_f32(y.raw_value(), x.raw_value()));
}

ae::q20_12_t atan(ae::q20_12_t y)
{
    return atan2(y, ae::q20_12_t{1});
}

uint32_t secondsToSamples(ae::q20_12_t seconds, uint32_t sampleRate)
{
    uint32_t wholeSeconds = static_cast<uint32_t>(seconds);
    ae::q20_12_t fractionalSeconds = seconds - ae::q20_12_t{wholeSeconds};
    uint32_t fractionalSamples = static_cast<uint32_t>(fractionalSeconds * sampleRate);
    return (wholeSeconds * sampleRate) + fractionalSamples;
}
#else
ae::q20_12_t mod(ae::q20_12_t num, ae::q20_12_t den)
{
    if (den.raw_value() == 0)
    {
        return ae::q20_12_t{0};
    }
    return ae::q20_12_t::from_raw_value(num.raw_value() % den.raw_value());
}

ae::angle16_t radiansToAngle(ae::q20_12_t radians)
{
    return static_cast<ae::angle16_t>((static_cast<int64_t>(radians.raw_value()) * 5215) / 4096);
}

ae::angle16_t degreesToCyclicAngle(ae::q20_12_t degrees)
{
    return static_cast<ae::angle16_t>((static_cast<int64_t>(degrees.raw_value()) * 32768 / 360) >> 12);
}

ae::q20_12_t angleToRadians(ae::angle16_t angle)
{
    int32_t rawRad = (static_cast<int32_t>(angle) * 51472) >> 16;
    return ae::q20_12_t::from_raw_value(rawRad);
}

ae::q4_12_t sin(ae::q20_12_t radians)
{
    const auto v = fpm::sin(radians);
    return ae::q4_12_t::from_raw_value(static_cast<int16_t>(v.raw_value()));
}

ae::q4_12_t sin(ae::angle16_t angle)
{
    return sin(angleToRadians(angle));
}

ae::q4_12_t cos(ae::q20_12_t radians)
{
    const auto v = fpm::cos(radians);
    return ae::q4_12_t::from_raw_value(static_cast<int16_t>(v.raw_value()));
}

ae::q4_12_t cos(ae::angle16_t angle)
{
    return cos(angleToRadians(angle));
}

ae::q20_12_t tan(ae::q20_12_t radians)
{
    return fpm::tan(radians);
}

ae::angle16_t asin(ae::q4_12_t ratio)
{
    return radiansToAngle(fpm::asin(ae::q20_12_t::from_raw_value(ratio.raw_value())));
}

ae::angle16_t acos(ae::q4_12_t ratio)
{
    return radiansToAngle(fpm::acos(ae::q20_12_t::from_raw_value(ratio.raw_value())));
}

ae::q20_12_t dot(ae::q20_12_t x1, ae::q20_12_t y1, ae::q20_12_t z1, ae::q20_12_t x2, ae::q20_12_t y2, ae::q20_12_t z2)
{
    return x1 * x2 + y1 * y2 + z1 * z2;
}

ae::q20_12_t lengthSq(ae::q20_12_t x, ae::q20_12_t y, ae::q20_12_t z)
{
    return dot(x, y, z, x, y, z);
}

ae::q20_12_t length(ae::q20_12_t x, ae::q20_12_t y, ae::q20_12_t z)
{
    return sqrt(lengthSq(x, y, z));
}

void normalize(ae::q20_12_t& x, ae::q20_12_t& y, ae::q20_12_t& z)
{
    const ae::q20_12_t len = length(x, y, z);
    if (len > ae::q20_12_t{0})
    {
        x = div(x, len);
        y = div(y, len);
        z = div(z, len);
    }
}

ae::q20_12_t randFrac()
{
    uint32_t r = static_cast<uint32_t>(std::rand()) % 4096u;
    return ae::q20_12_t::from_raw_value(static_cast<int32_t>(r));
}

ae::q20_12_t atan2(ae::q20_12_t y, ae::q20_12_t x)
{
    if (y.raw_value() == 0 && x.raw_value() == 0)
    {
        return ae::q20_12_t{0};
    }
    return fpm::atan2(y, x);
}

ae::q20_12_t atan(ae::q20_12_t y)
{
    return atan2(y, ae::q20_12_t{1});
}

uint32_t secondsToSamples(ae::q20_12_t seconds, uint32_t sampleRate)
{
    uint32_t wholeSeconds = static_cast<uint32_t>(seconds);
    ae::q20_12_t fractionalSeconds = seconds - ae::q20_12_t{wholeSeconds};
    uint32_t fractionalSamples = static_cast<uint32_t>(fractionalSeconds * sampleRate);
    return (wholeSeconds * sampleRate) + fractionalSamples;
}
#endif // __NDS__

ae::q20_12_t clamp(ae::q20_12_t v, ae::q20_12_t lo, ae::q20_12_t hi)
{
    if (v < lo)
    {
        return lo;
    }
    if (v > hi)
    {
        return hi;
    }
    return v;
}

ae::q20_12_t lerp(ae::q20_12_t a, ae::q20_12_t b, ae::q20_12_t t)
{
    return a + (b - a) * t;
}

int lerp(int a, int b, ae::q20_12_t t)
{
    const ae::q20_12_t delta = ae::q20_12_t{b - a} * t;
    return a + static_cast<int>(delta);
}

ae::q20_12_t ease(EaseMode mode, ae::q20_12_t t)
{
    t = clamp(t, ae::q20_12_t{0}, ae::q20_12_t{1});

    switch (mode)
    {
    case EaseMode::IN_QUAD:
        return t * t;
    case EaseMode::OUT_QUAD:
        return t * (ae::q20_12_t{2} - t);
    case EaseMode::IN_OUT_QUAD:
    {
        if (t < ae::q20_12_t::from_raw_value(2048)) // 0.5
        {
            return ae::q20_12_t{2} * t * t;
        }
        // -1 + (4 - 2t) * t
        return ae::q20_12_t{-1} + (ae::q20_12_t{4} - ae::q20_12_t{2} * t) * t;
    }
    case EaseMode::IN_CUBIC:
        return t * t * t;
    case EaseMode::OUT_CUBIC:
    {
        const ae::q20_12_t f = t - ae::q20_12_t{1};
        return f * f * f + ae::q20_12_t{1};
    }
    case EaseMode::IN_OUT_CUBIC:
    {
        if (t < ae::q20_12_t::from_raw_value(2048)) // 0.5
        {
            return ae::q20_12_t{4} * t * t * t;
        }
        const ae::q20_12_t f = ae::q20_12_t{2} * t - ae::q20_12_t{2};
        return ae::q20_12_t::from_raw_value(2048) * f * f * f + ae::q20_12_t{1};
    }
    case EaseMode::IN_BACK:
    {
        // s ≈ 1.70158 → raw 1.70158 * 4096 ≈ 6970
        const ae::q20_12_t s = ae::q20_12_t::from_raw_value(6970);
        return t * t * ((s + ae::q20_12_t{1}) * t - s);
    }
    case EaseMode::OUT_BACK:
    {
        const ae::q20_12_t s = ae::q20_12_t::from_raw_value(6970);
        const ae::q20_12_t f = t - ae::q20_12_t{1};
        return f * f * ((s + ae::q20_12_t{1}) * f + s) + ae::q20_12_t{1};
    }
    case EaseMode::LINEAR:
    default:
        return t;
    }
}
} // namespace aegis::math
