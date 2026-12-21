#include "haylen/math/Easing.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "haylen/math/Math.hpp"

namespace haylen::math {

float Easing::bounceOut(float t) noexcept {
    constexpr float n = 7.5625F;
    constexpr float d = 2.75F;

    if (t < 1.0F / d) {
        return n * t * t;
    }

    if (t < 2.0F / d) {
        t -= 1.5F / d;
        return n * t * t + 0.75F;
    }

    if (t < 2.5F / d) {
        t -= 2.25F / d;
        return n * t * t + 0.9375F;
    }

    t -= 2.625F / d;
    return n * t * t + 0.984375F;
}

float Easing::inOut(float t, Curve curve) noexcept {
    return t < 0.5F ? curve(t * 2.0F) * 0.5F : 1.0F - curve((1.0F - t) * 2.0F) * 0.5F;
}

float Easing::out(float t, Curve curve) noexcept {
    return 1.0F - curve(1.0F - t);
}

// Whole powers multiply, so every curve of the engine gives the same bits on every platform, as the steps of a simulation need.
float Easing::power(float t, int exponent) noexcept {
    float result = 1.0F;
    for (int factor = 0; factor < exponent; ++factor) {
        result *= t;
    }

    return result;
}

float Easing::exp2(float power) noexcept {
    return Math::exp(power * kLn2);
}

float Easing::sineIn(float t) noexcept {
    return 1.0F - Math::cos(t * Math::kHalfPi);
}

float Easing::quadIn(float t) noexcept {
    return power(t, 2);
}

float Easing::cubicIn(float t) noexcept {
    return power(t, 3);
}

float Easing::quartIn(float t) noexcept {
    return power(t, 4);
}

float Easing::quintIn(float t) noexcept {
    return power(t, 5);
}

float Easing::expoIn(float t) noexcept {
    return t <= 0.0F ? 0.0F : exp2(10.0F * t - 10.0F);
}

float Easing::circIn(float t) noexcept {
    return 1.0F - std::sqrt(1.0F - t * t);
}

float Easing::backIn(float t, float overshoot) noexcept {
    return (overshoot + 1.0F) * t * t * t - overshoot * t * t;
}

// Penner's elastic curve. An amplitude below 1 cannot reach the end value, so it counts as 1.
float Easing::elasticIn(float t, float amplitude, float period) noexcept {
    if (t <= 0.0F || t >= 1.0F) {
        return t;
    }

    const float safePeriod = std::max(period, 1e-4F);
    const float safeAmplitude = std::max(amplitude, 1.0F);
    const float shift = safePeriod / Math::kTau * Math::asin(1.0F / safeAmplitude);
    const float x = t - 1.0F;
    return -(safeAmplitude * exp2(10.0F * x) * Math::sin((x - shift) * Math::kTau / safePeriod));
}

float Easing::bezierComponent(float u, float first, float second) noexcept {
    const float inverse = 1.0F - u;
    return 3.0F * inverse * inverse * u * first + 3.0F * inverse * u * u * second + u * u * u;
}

float Easing::bezierSlope(float u, float first, float second) noexcept {
    const float inverse = 1.0F - u;
    return 3.0F * inverse * inverse * first + 6.0F * inverse * u * (second - first) + 3.0F * u * u * (1.0F - second);
}

float Easing::bounceIn(float t) noexcept {
    return 1.0F - bounceOut(1.0F - t);
}

float Easing::apply(Type curve, float t) noexcept {
    t = Math::saturate(t);

    switch (curve) {
    case Type::Linear:
        return t;
    case Type::SineIn:
        return sineIn(t);
    case Type::SineOut:
        return out(t, sineIn);
    case Type::SineInOut:
        return inOut(t, sineIn);
    case Type::QuadIn:
        return quadIn(t);
    case Type::QuadOut:
        return out(t, quadIn);
    case Type::QuadInOut:
        return inOut(t, quadIn);
    case Type::CubicIn:
        return cubicIn(t);
    case Type::CubicOut:
        return out(t, cubicIn);
    case Type::CubicInOut:
        return inOut(t, cubicIn);
    case Type::QuartIn:
        return quartIn(t);
    case Type::QuartOut:
        return out(t, quartIn);
    case Type::QuartInOut:
        return inOut(t, quartIn);
    case Type::QuintIn:
        return quintIn(t);
    case Type::QuintOut:
        return out(t, quintIn);
    case Type::QuintInOut:
        return inOut(t, quintIn);
    case Type::ExpoIn:
        return expoIn(t);
    case Type::ExpoOut:
        return out(t, expoIn);
    case Type::ExpoInOut:
        return inOut(t, expoIn);
    case Type::CircIn:
        return circIn(t);
    case Type::CircOut:
        return out(t, circIn);
    case Type::CircInOut:
        return inOut(t, circIn);
    case Type::BackIn:
    case Type::BackOut:
    case Type::BackInOut:
        return apply(curve, t, kBackOvershoot, 0.0F);
    case Type::ElasticIn:
    case Type::ElasticOut:
    case Type::ElasticInOut:
        return apply(curve, t, kElasticAmplitude, kElasticPeriod);
    case Type::BounceIn:
        return bounceIn(t);
    case Type::BounceOut:
        return bounceOut(t);
    case Type::BounceInOut:
        return inOut(t, bounceIn);
    }
    return t;
}

float Easing::apply(Type curve, float t, float first, float second) noexcept {
    t = Math::saturate(t);

    switch (curve) {
    case Type::BackIn:
    case Type::BackOut:
    case Type::BackInOut:
        return shape(curve, t, [first](float x) { return backIn(x, first); });
    case Type::ElasticIn:
    case Type::ElasticOut:
    case Type::ElasticInOut:
        return shape(curve, t, [first, second](float x) { return elasticIn(x, first, second); });
    default:
        return apply(curve, t);
    }
}

// The counts run in 64 bits, so no count of steps overflows, and a progress that is not a number has no step.
float Easing::steps(float t, int count, StepPosition position) noexcept {
    if (std::isnan(t)) {
        return t;
    }

    t = Math::saturate(t);
    const std::int64_t stepCount = std::max(count, 1);
    auto step = static_cast<std::int64_t>(std::floor(t * static_cast<float>(stepCount)));
    if (position == StepPosition::Start || position == StepPosition::Both) {
        ++step;
    }

    std::int64_t jumps = stepCount;
    if (position == StepPosition::Both) {
        jumps = stepCount + 1;
    } else if (position == StepPosition::None) {
        jumps = std::max<std::int64_t>(stepCount - 1, 1);
    }

    return std::clamp(static_cast<float>(step) / static_cast<float>(jumps), 0.0F, 1.0F);
}

float Easing::cubicBezier(float t, float x1, float y1, float x2, float y2) noexcept {
    const float parameter = solveCubicBezierTime(Math::saturate(t), Math::saturate(x1), Math::saturate(x2));
    return bezierComponent(parameter, y1, y2);
}

float Easing::solveCubicBezierTime(float x, float x1, float x2) noexcept {
    constexpr int kIterations = 24;
    constexpr float kPrecision = 1e-7F;
    float low = 0.0F;
    float high = 1.0F;
    float parameter = x;
    for (int iteration = 0; iteration < kIterations; ++iteration) {
        const float error = bezierComponent(parameter, x1, x2) - x;
        if (std::fabs(error) <= kPrecision) {
            return parameter;
        }

        if (error > 0.0F) {
            high = parameter;
        } else {
            low = parameter;
        }

        const float slope = bezierSlope(parameter, x1, x2);
        float next = slope > kPrecision ? parameter - error / slope : (low + high) * 0.5F;
        if (next <= low || next >= high) {
            next = (low + high) * 0.5F;
        }

        parameter = next;
    }

    return parameter;
}

std::optional<Easing::StepPosition> Easing::parseStepPosition(std::string_view text) noexcept {
    for (const auto& [candidate, position] : core::EnumNames<StepPosition>::kNames) {
        if (candidate == text) {
            return position;
        }
    }

    return std::nullopt;
}

std::string_view Easing::stepPositionName(StepPosition position) noexcept {
    return core::EnumNames<StepPosition>::kNames[static_cast<std::size_t>(position)].first;
}

std::optional<Easing::Type> Easing::parse(std::string_view text) noexcept {
    for (const auto& [candidate, curve] : core::EnumNames<Type>::kNames) {
        if (candidate == text) {
            return curve;
        }
    }

    return std::nullopt;
}

std::string_view Easing::name(Type curve) noexcept {
    return core::EnumNames<Type>::kNames[static_cast<std::size_t>(curve)].first;
}

} // namespace haylen::math
