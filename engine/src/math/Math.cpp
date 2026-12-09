#include "haylen/math/Math.hpp"

#include <limits>

namespace haylen::math {

// The functions compute in double precision with additions, multiplications and divisions alone, which IEEE 754 rounds the same way everywhere, and the engine compiles without contracting them into fused operations, so every platform reaches the same float.
float Math::sin(float angle) noexcept {
    std::int64_t quarters = 0;
    const double reduced = reduce(angle, quarters);
    switch (quarters & 3) {
    case 0:
        return static_cast<float>(sinNearZero(reduced));
    case 1:
        return static_cast<float>(cosNearZero(reduced));
    case 2:
        return static_cast<float>(-sinNearZero(reduced));
    default:
        return static_cast<float>(-cosNearZero(reduced));
    }
}

float Math::cos(float angle) noexcept {
    std::int64_t quarters = 0;
    const double reduced = reduce(angle, quarters);
    switch (quarters & 3) {
    case 0:
        return static_cast<float>(cosNearZero(reduced));
    case 1:
        return static_cast<float>(-sinNearZero(reduced));
    case 2:
        return static_cast<float>(-cosNearZero(reduced));
    default:
        return static_cast<float>(sinNearZero(reduced));
    }
}

// The power splits into whole steps of the natural logarithm of 2, which scale the result exactly, and a remainder within half a step, whose exponential a rational approximation gives.
float Math::exp(float power) noexcept {
    static constexpr double kLn2High = 6.93147180369123816490e-01;
    static constexpr double kLn2Low = 1.90821492927058770002e-10;
    static constexpr double kInverseLn2 = 1.44269504088896338700e+00;
    static constexpr double kP1 = 1.66666666666666019037e-01;
    static constexpr double kP2 = -2.77777777770155933842e-03;
    static constexpr double kP3 = 6.61375632143793436117e-05;
    static constexpr double kP4 = -1.65339022054652515390e-06;
    static constexpr double kP5 = 4.13813679705723846039e-08;
    // Beyond these powers the float result is infinite or zero.
    static constexpr float kOverflow = 88.8F;
    static constexpr float kUnderflow = -104.0F;

    if (std::isnan(power)) {
        return power;
    }
    if (power > kOverflow) {
        return std::numeric_limits<float>::infinity();
    }
    if (power < kUnderflow) {
        return 0.0F;
    }

    const double value = power;
    const double steps = std::nearbyint(value * kInverseLn2);
    const double high = value - steps * kLn2High;
    const double low = steps * kLn2Low;
    const double remainder = high - low;
    const double square = remainder * remainder;
    const double series = remainder - square * (kP1 + square * (kP2 + square * (kP3 + square * (kP4 + square * kP5))));
    const double scaled = 1.0 - ((low - (remainder * series) / (2.0 - series)) - high);
    return static_cast<float>(std::ldexp(scaled, static_cast<int>(steps)));
}

double Math::sinNearZero(double angle) noexcept {
    static constexpr double kS1 = -1.66666666666666324348e-01;
    static constexpr double kS2 = 8.33333333332248946124e-03;
    static constexpr double kS3 = -1.98412698298579493134e-04;
    static constexpr double kS4 = 2.75573137070700676789e-06;
    static constexpr double kS5 = -2.50507602534068634195e-08;
    static constexpr double kS6 = 1.58969099521155010221e-10;

    const double square = angle * angle;
    const double cube = square * angle;
    const double tail = kS2 + square * (kS3 + square * (kS4 + square * (kS5 + square * kS6)));
    return angle + cube * (kS1 + square * tail);
}

double Math::cosNearZero(double angle) noexcept {
    static constexpr double kC1 = 4.16666666666666019037e-02;
    static constexpr double kC2 = -1.38888888888741095749e-03;
    static constexpr double kC3 = 2.48015872894767294178e-05;
    static constexpr double kC4 = -2.75573143513906633035e-07;
    static constexpr double kC5 = 2.08757232129817482790e-09;
    static constexpr double kC6 = -1.13596475577881948265e-11;

    const double square = angle * angle;
    const double series = square * (kC1 + square * (kC2 + square * (kC3 + square * (kC4 + square * (kC5 + square * kC6)))));
    const double half = 0.5 * square;
    const double rest = 1.0 - half;
    return rest + (((1.0 - rest) - half) + square * series);
}

// The quarter turn splits into a part of 33 bits and the rest, so the product with the count of quarter turns of any float angle up to a million radians is exact.
double Math::reduce(double angle, std::int64_t& quarters) noexcept {
    static constexpr double kTwoOverPi = 6.36619772367581382433e-01;
    static constexpr double kQuarterHigh = 1.57079632673412561417e+00;
    static constexpr double kQuarterLow = 6.07710050650619224932e-11;

    const double count = std::nearbyint(angle * kTwoOverPi);
    quarters = static_cast<std::int64_t>(count);
    return (angle - count * kQuarterHigh) - count * kQuarterLow;
}

} // namespace haylen::math
