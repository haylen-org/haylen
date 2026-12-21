#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
namespace haylen::math {

// The standard easing curves, which map progress from 0 to 1 onto an eased 0 to 1.
class Easing final {
  public:
    enum class Type : std::uint8_t {
        Linear,
        SineIn,
        SineOut,
        SineInOut,
        QuadIn,
        QuadOut,
        QuadInOut,
        CubicIn,
        CubicOut,
        CubicInOut,
        QuartIn,
        QuartOut,
        QuartInOut,
        QuintIn,
        QuintOut,
        QuintInOut,
        ExpoIn,
        ExpoOut,
        ExpoInOut,
        CircIn,
        CircOut,
        CircInOut,
        BackIn,
        BackOut,
        BackInOut,
        ElasticIn,
        ElasticOut,
        ElasticInOut,
        BounceIn,
        BounceOut,
        BounceInOut,
    };

    // Where the jumps of a steps curve fall, like the jump terms of CSS `steps()`: `Start` jumps at the start of each step, `End` at its end, `Both` at both ends of the range and `None` at neither.
    enum class StepPosition : std::uint8_t {
        Start,
        End,
        Both,
        None,
    };

    static constexpr float kBackOvershoot = 1.70158F;
    static constexpr float kElasticAmplitude = 1.0F;
    static constexpr float kElasticPeriod = 0.3F;

    // Evaluates the easing curve at `t`, which is clamped to [0, 1].
    [[nodiscard]] static float apply(Type curve, float t) noexcept;

    // Evaluates a back curve with its overshoot, or an elastic curve with its amplitude and period, at `t` clamped to [0, 1]. Any other curve ignores the parameters.
    [[nodiscard]] static float apply(Type curve, float t, float first, float second) noexcept;

    // Evaluates `count` equal steps from 0 to 1 at `t` clamped to [0, 1].
    [[nodiscard]] static float steps(float t, int count, StepPosition position) noexcept;

    // Evaluates the CSS cubic Bézier curve through (0, 0), (x1, y1), (x2, y2) and (1, 1) at `t` clamped to [0, 1]. The x coordinates are clamped to [0, 1] like CSS requires.
    [[nodiscard]] static float cubicBezier(float t, float x1, float y1, float x2, float y2) noexcept;

    // Returns the parameter at which the time of a cubic Bézier curve from 0 to 1, whose inner points lie at the times `x1` and `x2` within [0, 1], reaches `x`, which is the one solver of every Bézier curve of the engine, the easings and the keys of animation tracks alike. Newton steps find it, inside an interval around the answer that every step narrows, with a bisection of that interval whenever a step would leave it, so it converges on any curve.
    [[nodiscard]] static float solveCubicBezierTime(float x, float x1, float x2) noexcept;

    // Resolves names such as `linear`, `quadOut` or `elasticInOut`.
    [[nodiscard]] static std::optional<Type> parse(std::string_view text) noexcept;
    [[nodiscard]] static std::string_view name(Type curve) noexcept;

    [[nodiscard]] static std::optional<StepPosition> parseStepPosition(std::string_view text) noexcept;
    [[nodiscard]] static std::string_view stepPositionName(StepPosition position) noexcept;

  private:
    using Curve = float (*)(float) noexcept;

    static constexpr float kLn2 = 0.693147180559945309F;

    // Shapes an in curve as the in, out or in-out variant that the type names.
    template <typename In> [[nodiscard]] static float shape(Type curve, float t, In in) noexcept {
        const int variant = (static_cast<int>(curve) - 1) % 3;
        if (variant == 0) {
            return in(t);
        }

        if (variant == 1) {
            return 1.0F - in(1.0F - t);
        }

        return t < 0.5F ? in(t * 2.0F) * 0.5F : 1.0F - in((1.0F - t) * 2.0F) * 0.5F;
    }

    [[nodiscard]] static float backIn(float t, float overshoot) noexcept;
    [[nodiscard]] static float elasticIn(float t, float amplitude, float period) noexcept;
    [[nodiscard]] static float bezierComponent(float u, float first, float second) noexcept;
    [[nodiscard]] static float bezierSlope(float u, float first, float second) noexcept;

    [[nodiscard]] static float out(float t, Curve curve) noexcept;
    [[nodiscard]] static float inOut(float t, Curve curve) noexcept;
    [[nodiscard]] static float power(float t, int exponent) noexcept;
    // Two to the power, through the exponential of the engine.
    [[nodiscard]] static float exp2(float power) noexcept;
    [[nodiscard]] static float sineIn(float t) noexcept;
    [[nodiscard]] static float quadIn(float t) noexcept;
    [[nodiscard]] static float cubicIn(float t) noexcept;
    [[nodiscard]] static float quartIn(float t) noexcept;
    [[nodiscard]] static float quintIn(float t) noexcept;
    [[nodiscard]] static float expoIn(float t) noexcept;
    [[nodiscard]] static float circIn(float t) noexcept;
    [[nodiscard]] static float bounceIn(float t) noexcept;
    [[nodiscard]] static float bounceOut(float t) noexcept;
};

} // namespace haylen::math

namespace haylen::core {

template <> struct EnumNames<haylen::math::Easing::Type> : EnumTable<haylen::math::Easing::Type> {
    static constexpr std::array<Entry, 31> kNames{{
        {"linear", Value::Linear}, {"sineIn", Value::SineIn}, {"sineOut", Value::SineOut}, {"sineInOut", Value::SineInOut}, {"quadIn", Value::QuadIn}, {"quadOut", Value::QuadOut}, {"quadInOut", Value::QuadInOut}, {"cubicIn", Value::CubicIn}, {"cubicOut", Value::CubicOut}, {"cubicInOut", Value::CubicInOut}, {"quartIn", Value::QuartIn}, {"quartOut", Value::QuartOut}, {"quartInOut", Value::QuartInOut}, {"quintIn", Value::QuintIn}, {"quintOut", Value::QuintOut}, {"quintInOut", Value::QuintInOut}, {"expoIn", Value::ExpoIn}, {"expoOut", Value::ExpoOut}, {"expoInOut", Value::ExpoInOut}, {"circIn", Value::CircIn}, {"circOut", Value::CircOut}, {"circInOut", Value::CircInOut}, {"backIn", Value::BackIn}, {"backOut", Value::BackOut}, {"backInOut", Value::BackInOut}, {"elasticIn", Value::ElasticIn}, {"elasticOut", Value::ElasticOut}, {"elasticInOut", Value::ElasticInOut}, {"bounceIn", Value::BounceIn}, {"bounceOut", Value::BounceOut}, {"bounceInOut", Value::BounceInOut},
    }};
};

template <> struct EnumNames<haylen::math::Easing::StepPosition> : EnumTable<haylen::math::Easing::StepPosition> {
    static constexpr std::array<Entry, 4> kNames{{
        {"start", Value::Start},
        {"end", Value::End},
        {"both", Value::Both},
        {"none", Value::None},
    }};
};

} // namespace haylen::core
