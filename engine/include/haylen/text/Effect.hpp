#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>

#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::text {

// An animation that rich text runs over the glyphs inside its tag each frame, such as `[wave amp=20 freq=5]`. An effect runs once for each tag and frame over every glyph of the tag. The built-in effects are `wave`, `shake`, `tornado`, `fade`, `rainbow` and `pulse`.
class Effect final {
  public:
    // What an effect sees of one glyph, and the offset, color and visibility it may change. The index counts the characters inside the tag and the character counts them in the whole text. The position is the pen position on the baseline.
    struct Glyph {
        std::size_t index = 0;
        std::size_t character = 0;
        char32_t codePoint = 0;
        math::Vec2 position{};
        math::Vec2 offset{};
        math::Color color = math::Color::white();
        bool visible = true;
    };

    // The glyphs of one tag in one frame, in the order of the text, and the seconds the text has run. The glyphs live in storage that the text reuses every frame.
    struct Run {
        std::span<Glyph> glyphs;
        double time = 0.0;
    };

    // The attributes of an effect tag, where a value given as `[name=value]` is the attribute named `value`. Numbers and colors are read once, when the markup is set, rather than for every glyph.
    class Parameters final {
      public:
        Parameters() = default;
        Parameters(std::string effectName, std::map<std::string, std::string, std::less<>> attributes);

        [[nodiscard]] const std::string& getEffect() const noexcept {
            return effect;
        }
        [[nodiscard]] const std::map<std::string, std::string, std::less<>>& getValues() const noexcept {
            return values;
        }
        [[nodiscard]] bool has(std::string_view key) const;

        // Reads an attribute, or the default when the tag leaves it out, and throws when the attribute holds something else.
        [[nodiscard]] float getNumber(std::string_view key, float byDefault) const;
        [[nodiscard]] math::Color getColor(std::string_view key, math::Color byDefault) const;

      private:
        std::string effect;
        std::map<std::string, std::string, std::less<>> values;
        std::map<std::string, float, std::less<>> numbers;
        std::map<std::string, math::Color, std::less<>> colors;
    };

    using Function = std::function<void(const Run& run, const Parameters& parameters)>;

    static void wave(const Run& run, const Parameters& parameters);
    static void shake(const Run& run, const Parameters& parameters);
    static void tornado(const Run& run, const Parameters& parameters);
    static void fade(const Run& run, const Parameters& parameters);
    static void rainbow(const Run& run, const Parameters& parameters);
    static void pulse(const Run& run, const Parameters& parameters);

  private:
    // Positions along the line shift the phase of the moving effects, one full turn every this many pixels times tau.
    static constexpr float kPhaseSpan = 50.0F;

    // The steps of a shake count around this many, so the step of any time and rate is a whole number that a 64-bit integer holds.
    static constexpr double kShakeSteps = 4611686018427387904.0;

    // The furthest that a built-in effect moves a glyph, which keeps its place a number whatever the markup asks for.
    static constexpr float kLargestLength = 1000000.0F;

    [[nodiscard]] static float readLength(const Parameters& parameters, std::string_view key, float byDefault);
    [[nodiscard]] static float ease(float value, float curve) noexcept;
    [[nodiscard]] static float pingPong(double value, double length) noexcept;
    [[nodiscard]] static float randomAngle(std::size_t character, std::int64_t step) noexcept;
};

} // namespace haylen::text
