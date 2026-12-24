#pragma once

#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Effect.hpp"

namespace haylen::text {

// A text effect described by data, which the engine plays without a script: keys over time that every glyph of the tag follows, each glyph later than the one before it by the stagger. A key moves the glyph by its offset and multiplies its color, and the curve of a key eases the way to the next key. The attribute `speed` of the tag multiplies the time, such as `[bounce speed=2]`.
class KeyframeEffect final {
  public:
    struct Key {
        float time = 0.0F;
        math::Vec2 offset{};
        math::Color color = math::Color::white();
        math::Easing::Type easing = math::Easing::Type::Linear;
    };

    // The keys in order of their time, the seconds each glyph starts after the glyph before it, and whether the keys play again from the first once the last one passed, or hold the last one.
    struct Options {
        std::vector<Key> keys;
        float stagger = 0.0F;
        bool loop = true;
    };

    // Throws `std::invalid_argument` without keys, with a time or a stagger that is negative or not finite, or with keys out of order of their time.
    explicit KeyframeEffect(Options value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    void apply(const Effect::Run& run, const Effect::Parameters& parameters) const;

  private:
    // Returns the time of the keys that a glyph plays at a time of the text, before the first key, wrapped by the length of the keys or held at the last key.
    [[nodiscard]] float place(double time) const noexcept;

    // Returns the key that the keys reach at a time between their first and last key.
    [[nodiscard]] Key sample(float time) const noexcept;

    Options options;
};

} // namespace haylen::text
