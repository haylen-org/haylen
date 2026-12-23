#include "haylen/math/Math.hpp"

#include <array>
#include <cstddef>
#include <limits>

namespace haylen::math {

// The functions compute in double precision with additions, multiplications and divisions alone, which IEEE 754 rounds the same way everywhere, and the engine compiles without contracting them into fused operations, so every platform reaches the same number.
float Math::sin(float angle) noexcept {
    return static_cast<float>(sin(static_cast<double>(angle)));
}

double Math::sin(double angle) noexcept {
    std::int64_t quarters = 0;
    const double reduced = reduce(angle, quarters);
    switch (quarters & 3) {
    case 0:
        return sinNearZero(reduced);
    case 1:
        return cosNearZero(reduced);
    case 2:
        return -sinNearZero(reduced);
    default:
        return -cosNearZero(reduced);
    }
}

float Math::cos(float angle) noexcept {
    return static_cast<float>(cos(static_cast<double>(angle)));
}

double Math::cos(double angle) noexcept {
    std::int64_t quarters = 0;
    const double reduced = reduce(angle, quarters);
    switch (quarters & 3) {
    case 0:
        return cosNearZero(reduced);
    case 1:
        return -sinNearZero(reduced);
    case 2:
        return -cosNearZero(reduced);
    default:
        return sinNearZero(reduced);
    }
}

double Math::tan(double angle) noexcept {
    return sin(angle) / cos(angle);
}

float Math::asin(float value) noexcept {
    return static_cast<float>(asin(static_cast<double>(value)));
}

// A value within half of zero takes the arcsine near zero, and a larger one takes it from the arcsine of the square root of half its distance to 1, through the identity of the half angle, so every value keeps the precision of the ratio.
double Math::asin(double value) noexcept {
    static constexpr double kQuarterHigh = 1.57079632679489655800e+00;
    static constexpr double kQuarterLow = 6.12323399573676603587e-17;

    if (std::isnan(value) || value > 1.0 || value < -1.0) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    const double magnitude = std::fabs(value);
    if (magnitude < 0.5) {
        const double square = value * value;
        return value + value * asinRatio(square);
    }

    const double half = (1.0 - magnitude) * 0.5;
    const double root = std::sqrt(half);
    const double angle = kQuarterHigh - (2.0 * (root + root * asinRatio(half)) - kQuarterLow);
    return value < 0.0 ? -angle : angle;
}

float Math::acos(float value) noexcept {
    return static_cast<float>(acos(static_cast<double>(value)));
}

// The arccosine takes the same ratio as the arcsine, near zero from a quarter turn and near either end from the square root of half the distance to that end.
double Math::acos(double value) noexcept {
    static constexpr double kQuarterHigh = 1.57079632679489655800e+00;
    static constexpr double kQuarterLow = 6.12323399573676603587e-17;
    static constexpr double kHalfTurn = 3.14159265358979311600e+00;

    if (std::isnan(value) || value > 1.0 || value < -1.0) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    if (std::fabs(value) < 0.5) {
        return kQuarterHigh - (value - (kQuarterLow - value * asinRatio(value * value)));
    }

    if (value < 0.0) {
        const double half = (1.0 + value) * 0.5;
        const double root = std::sqrt(half);
        return kHalfTurn - 2.0 * (root + (root * asinRatio(half) - kQuarterLow));
    }

    const double half = (1.0 - value) * 0.5;
    const double root = std::sqrt(half);
    return 2.0 * (root + root * asinRatio(half));
}

// The quadrant of the point turns the arctangent of the ratio of its coordinates, and the axes and the infinities take the angles that the C library gives them.
float Math::atan2(float y, float x) noexcept {
    return static_cast<float>(atan2(static_cast<double>(y), static_cast<double>(x)));
}

double Math::atan2(double y, double x) noexcept {
    static constexpr double kQuarter = 1.57079632679489655800e+00;
    static constexpr double kHalfTurn = 3.14159265358979311600e+00;

    if (std::isnan(y) || std::isnan(x)) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    const bool left = std::signbit(x);
    if (y == 0.0) {
        return left ? std::copysign(kHalfTurn, y) : y;
    }

    const double up = std::fabs(y);
    const double across = std::fabs(x);
    double angle = 0.0;
    if (std::isinf(up) && std::isinf(across)) {
        angle = kQuarter * 0.5;
    } else if (std::isinf(up) || across == 0.0) {
        angle = kQuarter;
    } else if (!std::isinf(across)) {
        angle = atanPositive(up / across);
    }

    return std::copysign(left ? kHalfTurn - angle : angle, y);
}

// The value moves near one of the points 0, 0.5, 1 and 1.5, or past them to the inverse, whose arctangents are known, and a rational approximation gives the arctangent of the rest.
double Math::atanPositive(double value) noexcept {
    static constexpr std::array<double, 4> kKnownHigh{4.63647609000806093515e-01, 7.85398163397448278999e-01, 9.82793723247329054082e-01, 1.57079632679489655800e+00};
    static constexpr std::array<double, 4> kKnownLow{2.26987774529616870924e-17, 3.06161699786838301793e-17, 1.39033110312309984516e-17, 6.12323399573676603587e-17};
    static constexpr std::array<double, 11> kTerms{3.33333333333329318027e-01, -1.99999999998764832476e-01, 1.42857142725034663711e-01, -1.11111104054623557880e-01, 9.09088713343650656196e-02, -7.69187620504482999495e-02, 6.66107313738753120669e-02, -5.83357013379057348645e-02, 4.97687799461593236017e-02, -3.65315727442169155270e-02, 1.62858201153657823623e-02};

    int known = -1;
    double rest = value;
    if (value >= 2.4375) {
        known = 3;
        rest = -1.0 / value;
    } else if (value >= 1.1875) {
        known = 2;
        rest = (value - 1.5) / (1.0 + 1.5 * value);
    } else if (value >= 0.6875) {
        known = 1;
        rest = (value - 1.0) / (value + 1.0);
    } else if (value >= 0.4375) {
        known = 0;
        rest = (2.0 * value - 1.0) / (2.0 + value);
    }

    const double square = rest * rest;
    const double fourth = square * square;
    const double even = square * (kTerms[0] + fourth * (kTerms[2] + fourth * (kTerms[4] + fourth * (kTerms[6] + fourth * (kTerms[8] + fourth * kTerms[10])))));
    const double odd = fourth * (kTerms[1] + fourth * (kTerms[3] + fourth * (kTerms[5] + fourth * (kTerms[7] + fourth * kTerms[9]))));
    if (known < 0) {
        return rest - rest * (even + odd);
    }

    const auto index = static_cast<std::size_t>(known);
    return kKnownHigh[index] - ((rest * (even + odd) - kKnownLow[index]) - rest);
}

double Math::asinRatio(double square) noexcept {
    static constexpr double kP0 = 1.66666666666666657415e-01;
    static constexpr double kP1 = -3.25565818622400915405e-01;
    static constexpr double kP2 = 2.01212532134862925881e-01;
    static constexpr double kP3 = -4.00555345006794114027e-02;
    static constexpr double kP4 = 7.91534994289814532176e-04;
    static constexpr double kP5 = 3.47933107596021167570e-05;
    static constexpr double kQ1 = -2.40339491173441421878e+00;
    static constexpr double kQ2 = 2.02094576023350569471e+00;
    static constexpr double kQ3 = -6.88283971605453293030e-01;
    static constexpr double kQ4 = 7.70381505559019352791e-02;

    const double numerator = square * (kP0 + square * (kP1 + square * (kP2 + square * (kP3 + square * (kP4 + square * kP5)))));
    const double denominator = 1.0 + square * (kQ1 + square * (kQ2 + square * (kQ3 + square * kQ4)));
    return numerator / denominator;
}

// Near zero the odd terms of the series keep the precision that the difference of two exponentials loses, and a large value takes half its exponential twice, so the result reaches the largest numbers.
double Math::sinh(double value) noexcept {
    static constexpr double kLarge = 700.0;
    static constexpr int kLastTerm = 17;

    if (std::fabs(value) < 1.0) {
        const double square = value * value;
        double series = 1.0;
        for (int term = kLastTerm; term > 1; term -= 2) {
            series = 1.0 + series * square / static_cast<double>(term * (term - 1));
        }
        return value * series;
    }

    const double magnitude = std::fabs(value);
    if (magnitude > kLarge) {
        const double root = exp(magnitude * 0.5);
        return std::copysign(root * 0.5 * root, value);
    }

    const double grown = exp(magnitude);
    return std::copysign(0.5 * (grown - 1.0 / grown), value);
}

double Math::cosh(double value) noexcept {
    static constexpr double kLarge = 700.0;

    const double magnitude = std::fabs(value);
    if (magnitude > kLarge) {
        const double root = exp(magnitude * 0.5);
        return root * 0.5 * root;
    }

    const double grown = exp(magnitude);
    return 0.5 * (grown + 1.0 / grown);
}

double Math::tanh(double value) noexcept {
    // Past this value the ratio is the closest number to 1.
    static constexpr double kFlat = 22.0;

    return std::fabs(value) > kFlat ? std::copysign(1.0, value) : sinh(value) / cosh(value);
}

double Math::asinh(double value) noexcept {
    // Past this value its square would lose the 1 that the root adds to it, and at last overflow.
    static constexpr double kLarge = 0x1.0p28;

    const double magnitude = std::fabs(value);
    if (magnitude > kLarge) {
        return std::copysign(log(magnitude) + kLn2, value);
    }

    const double square = magnitude * magnitude;
    return std::copysign(logOnePlus(magnitude + square / (1.0 + std::sqrt(square + 1.0))), value);
}

double Math::acosh(double value) noexcept {
    static constexpr double kLarge = 0x1.0p28;

    if (value < 1.0) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    if (value > kLarge) {
        return log(value) + kLn2;
    }

    const double past = value - 1.0;
    return logOnePlus(past + std::sqrt(2.0 * past + past * past));
}

double Math::atanh(double value) noexcept {
    const double magnitude = std::fabs(value);
    return std::copysign(0.5 * logOnePlus(2.0 * magnitude / (1.0 - magnitude)), value);
}

float Math::exp(float power) noexcept {
    return toFloat(exp(static_cast<double>(power)));
}

// The power splits into whole steps of the natural logarithm of 2, which scale the result exactly, and a remainder within half a step, whose exponential a rational approximation gives.
double Math::exp(double power) noexcept {
    static constexpr double kInverseLn2 = 1.44269504088896338700e+00;
    static constexpr double kP1 = 1.66666666666666019037e-01;
    static constexpr double kP2 = -2.77777777770155933842e-03;
    static constexpr double kP3 = 6.61375632143793436117e-05;
    static constexpr double kP4 = -1.65339022054652515390e-06;
    static constexpr double kP5 = 4.13813679705723846039e-08;
    // Beyond these powers the result is infinite or zero.
    static constexpr double kOverflow = 709.782712893383973096;
    static constexpr double kUnderflow = -745.133219101941108420;

    if (std::isnan(power)) {
        return power;
    }
    if (power > kOverflow) {
        return std::numeric_limits<double>::infinity();
    }
    if (power < kUnderflow) {
        return 0.0;
    }

    const double steps = std::nearbyint(power * kInverseLn2);
    const double high = power - steps * kLn2High;
    const double low = steps * kLn2Low;
    const double remainder = high - low;
    const double square = remainder * remainder;
    const double series = remainder - square * (kP1 + square * (kP2 + square * (kP3 + square * (kP4 + square * kP5))));
    const double scaled = 1.0 - ((low - (remainder * series) / (2.0 - series)) - high);
    return std::ldexp(scaled, static_cast<int>(steps));
}

// The value splits into a power of 2 and a fraction around 1, whose logarithm a series of the ratio of its distance from 1 to its distance from -1 gives.
double Math::log(double value) noexcept {
    static constexpr double kHalfRoot = 7.07106781186547524401e-01;
    static constexpr double kL1 = 6.666666666666735130e-01;
    static constexpr double kL2 = 3.999999999940941908e-01;
    static constexpr double kL3 = 2.857142874366239149e-01;
    static constexpr double kL4 = 2.222219843214978396e-01;
    static constexpr double kL5 = 1.818357216161805012e-01;
    static constexpr double kL6 = 1.531383769920937332e-01;
    static constexpr double kL7 = 1.479819860511658591e-01;

    if (std::isnan(value) || value < 0.0) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    if (value == 0.0) {
        return -std::numeric_limits<double>::infinity();
    }
    if (std::isinf(value)) {
        return value;
    }

    int power = 0;
    double fraction = std::frexp(value, &power);
    if (fraction < kHalfRoot) {
        fraction *= 2.0;
        --power;
    }

    const double offset = fraction - 1.0;
    const double ratio = offset / (2.0 + offset);
    const double square = ratio * ratio;
    const double series = square * (kL1 + square * (kL2 + square * (kL3 + square * (kL4 + square * (kL5 + square * (kL6 + square * kL7))))));
    const double half = 0.5 * offset * offset;
    const auto steps = static_cast<double>(power);
    return steps * kLn2High - ((half - (ratio * (half + series) + steps * kLn2Low)) - offset);
}

// The power of 2 of the value adds to the logarithm of the fraction left, so a power of 2 gives its exponent exactly.
double Math::log2(double value) noexcept {
    if (!std::isfinite(value) || value <= 0.0) {
        return log(value);
    }

    int power = 0;
    const double fraction = std::frexp(value, &power) * 2.0;
    return static_cast<double>(power - 1) + log(fraction) / kLn2;
}

// The logarithm of 2 splits into a part whose product with the power of 2 of the value is exact and the rest, so a power of 10 gives its exponent exactly.
double Math::log10(double value) noexcept {
    static constexpr double kInverseLn10 = 4.34294481903251816668e-01;
    static constexpr double kLog2High = 3.01029995663611771306e-01;
    static constexpr double kLog2Low = 3.69423907715893078616e-13;

    if (!std::isfinite(value) || value <= 0.0) {
        return log(value);
    }

    int power = 0;
    double fraction = std::frexp(value, &power);
    if (power > 0) {
        fraction *= 2.0;
        --power;
    }

    const auto steps = static_cast<double>(power);
    return (steps * kLog2Low + kInverseLn10 * log(fraction)) + steps * kLog2High;
}

double Math::logOnePlus(double value) noexcept {
    const double sum = 1.0 + value;
    if (sum == 1.0 || std::isinf(sum)) {
        return value;
    }

    // The part of the value that the sum lost scales the logarithm back.
    return log(sum) * (value / (sum - 1.0));
}

float Math::pow(float base, float exponent) noexcept {
    return toFloat(pow(static_cast<double>(base), static_cast<double>(exponent)));
}

// A small whole exponent multiplies the base and a half takes its root, so the powers that have an exact result give it. Any other power is the exponential of the exponent times the logarithm of the base. A base below 0 takes its sign from whether the exponent is odd.
double Math::pow(double base, double exponent) noexcept {
    static constexpr double kMostProducts = 64.0;

    if (exponent == 0.0 || base == 1.0) {
        return 1.0;
    }
    if (std::isnan(base) || std::isnan(exponent)) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    const bool whole = std::trunc(exponent) == exponent;
    if (base < 0.0 && std::isfinite(base) && !whole) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    const double magnitude = std::fabs(base);
    const double size = std::fabs(exponent);
    double result = 1.0;
    if (whole && size <= kMostProducts) {
        const double product = multiply(magnitude, static_cast<int>(size));
        result = exponent < 0.0 ? 1.0 / product : product;
    } else if (exponent == 0.5) {
        result = std::sqrt(magnitude);
    } else if (magnitude != 1.0) {
        result = exp(exponent * log(magnitude));
    }

    const bool odd = std::fmod(size, 2.0) == 1.0;
    return std::signbit(base) && odd ? -result : result;
}

double Math::multiply(double value, int count) noexcept {
    double result = 1.0;
    double square = value;
    for (int rest = count; rest > 0; rest /= 2) {
        if (rest % 2 != 0) {
            result *= square;
        }
        square *= square;
    }
    return result;
}

// The exponential of a third of the logarithm comes close, and one step of the method of Newton brings the cube back to the value, so the root of a whole cube is whole.
double Math::cbrt(double value) noexcept {
    if (value == 0.0 || !std::isfinite(value)) {
        return value;
    }

    const double magnitude = std::fabs(value);
    const double close = exp(log(magnitude) / 3.0);
    const double root = close - (close * close * close - magnitude) / (3.0 * close * close);
    return std::copysign(root, value);
}

float Math::toFloat(double value) noexcept {
    constexpr double kLargest = std::numeric_limits<float>::max();
    if (std::fabs(value) > kLargest) {
        return value > 0.0 ? std::numeric_limits<float>::infinity() : -std::numeric_limits<float>::infinity();
    }
    return static_cast<float>(value);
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

// The quarter turn splits into a part of 33 bits and the rest, so the product with the count of quarter turns of any angle up to a million radians is exact. A larger angle first leaves out its whole turns.
double Math::reduce(double angle, std::int64_t& quarters) noexcept {
    static constexpr double kTwoOverPi = 6.36619772367581382433e-01;
    static constexpr double kQuarterHigh = 1.57079632673412561417e+00;
    static constexpr double kQuarterLow = 6.07710050650619224932e-11;

    static constexpr double kTurn = 6.28318530717958623200e+00;
    static constexpr double kMostExact = 1.0e6;

    const double turned = std::fabs(angle) > kMostExact ? std::fmod(angle, kTurn) : angle;
    if (std::isnan(turned)) {
        quarters = 0;
        return turned;
    }

    const double count = std::nearbyint(turned * kTwoOverPi);
    quarters = static_cast<std::int64_t>(count);
    return (turned - count * kQuarterHigh) - count * kQuarterLow;
}

} // namespace haylen::math
