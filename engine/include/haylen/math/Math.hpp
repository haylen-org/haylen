#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace haylen::math {

// Scalar constants and helpers shared by the whole engine.
class Math final {
  public:
    static constexpr float kPi = 3.14159265358979323846F;
    static constexpr float kTau = kPi * 2.0F;
    static constexpr float kHalfPi = kPi * 0.5F;
    // Standard gravity in meters per second squared, the pull of the Earth at sea level that weights, sensors and the default gravity of 3D measure against.
    static constexpr float kStandardGravity = 9.80665F;

    // Returns `from` and `to` exactly at 0 and 1.
    [[nodiscard]] static constexpr float lerp(float from, float to, float t) noexcept {
        return from * (1.0F - t) + to * t;
    }

    [[nodiscard]] static constexpr float inverseLerp(float from, float to, float value) noexcept {
        return from == to ? 0.0F : (value - from) / (to - from);
    }

    [[nodiscard]] static constexpr float remap(float value, float fromMin, float fromMax, float toMin, float toMax) noexcept {
        return lerp(toMin, toMax, inverseLerp(fromMin, fromMax, value));
    }

    [[nodiscard]] static constexpr float saturate(float value) noexcept {
        return std::clamp(value, 0.0F, 1.0F);
    }

    // Equal edges make a step, which is 0 below the edge and 1 from the edge on.
    [[nodiscard]] static constexpr float smoothstep(float edge0, float edge1, float value) noexcept {
        if (edge0 == edge1) {
            return value < edge0 ? 0.0F : 1.0F;
        }

        const float t = saturate(inverseLerp(edge0, edge1, value));
        return t * t * (3.0F - 2.0F * t);
    }

    [[nodiscard]] static constexpr float moveToward(float current, float target, float maxDelta) noexcept {
        if (current < target) {
            return std::min(current + maxDelta, target);
        }

        return std::max(current - maxDelta, target);
    }

    [[nodiscard]] static constexpr float sign(float value) noexcept {
        return value > 0.0F ? 1.0F : (value < 0.0F ? -1.0F : 0.0F);
    }

    [[nodiscard]] static constexpr float radians(float angle) noexcept {
        return angle * (kPi / 180.0F);
    }

    [[nodiscard]] static constexpr float degrees(float angle) noexcept {
        return angle * (180.0F / kPi);
    }

    [[nodiscard]] static bool approximately(float lhs, float rhs, float epsilon = 1e-5F) noexcept {
        return std::fabs(lhs - rhs) <= epsilon * std::max({1.0F, std::fabs(lhs), std::fabs(rhs)});
    }

    // Returns the angle wrapped into the range [-pi, pi).
    [[nodiscard]] static float wrapAngle(float angle) noexcept {
        const float wrapped = std::fmod(angle + kPi, kTau);
        return (wrapped < 0.0F ? wrapped + kTau : wrapped) - kPi;
    }

    // Returns the interpolation factor for frame-rate independent exponential smoothing at the given rate per second, the same to the bit on every platform.
    [[nodiscard]] static float dampFactor(float rate, float deltaSeconds) noexcept {
        return 1.0F - exp(-rate * deltaSeconds);
    }

    // The sine, cosine, arcsine, arccosine, arctangent, exponential, power and natural logarithm of the engine, which give the same result to the bit on every platform and compiler, unlike those of the C library. Physics, navigation, poses, easing, tweens and everything that feeds a step use them, so worlds step alike everywhere. The arcsine and arccosine of a value outside [-1, 1] are not a number, and `atan2` gives the angle of the point `(x, y)` from the positive x axis, from -pi to pi. The logarithm of 0 is negative infinity and that of a value below 0 is not a number. A base below 0 takes only whole exponents, and any other power of it is not a number.
    [[nodiscard]] static float sin(float angle) noexcept;
    [[nodiscard]] static double sin(double angle) noexcept;
    [[nodiscard]] static float cos(float angle) noexcept;
    [[nodiscard]] static double cos(double angle) noexcept;
    [[nodiscard]] static float asin(float value) noexcept;
    [[nodiscard]] static float acos(float value) noexcept;
    [[nodiscard]] static float atan2(float y, float x) noexcept;
    [[nodiscard]] static double atan2(double y, double x) noexcept;
    [[nodiscard]] static float exp(float power) noexcept;
    [[nodiscard]] static float pow(float base, float exponent) noexcept;
    [[nodiscard]] static double log(double value) noexcept;

  private:
    // The sine and cosine of an angle within a quarter turn of zero.
    [[nodiscard]] static double sinNearZero(double angle) noexcept;
    [[nodiscard]] static double cosNearZero(double angle) noexcept;
    // The ratio by which the arcsine of a value within half of zero exceeds the value, of the square of the value.
    [[nodiscard]] static double asinRatio(double square) noexcept;
    // The arctangent of a value of 0 or more.
    [[nodiscard]] static double atanPositive(double value) noexcept;
    // The float nearest to the exponential of a power in double precision.
    [[nodiscard]] static float expToFloat(double power) noexcept;
    // The angle reduced to within a quarter turn of zero, and the quarter turns taken from it.
    [[nodiscard]] static double reduce(double angle, std::int64_t& quarters) noexcept;
};

} // namespace haylen::math
