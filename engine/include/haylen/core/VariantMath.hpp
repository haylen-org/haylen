#pragma once

#include <cstdint>
#include <string>

#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The arithmetic that tweens and animation tracks need to travel between two values of the same kind: numbers, integers, vectors, colors, rotations and texts. Colors may go above 1 for HDR light, rotations travel by `slerp` along the shorter way, and integers round the way they travel.
class VariantMath final {
  public:
    // How a value travels from its start to its end. The interpolation `Angle` takes the shorter way around the circle in radians, `Integer` rounds numbers such as score counters, and `Hsv` blends colors through hue, saturation and value.
    enum class Interpolation : std::uint8_t {
        Linear,
        Angle,
        Integer,
        Hsv,
    };

    VariantMath() = delete;

    // Whether values of the kind travel, which every kind but null, booleans, objects, lists and maps does, since a list or a map has no value between two of its own.
    [[nodiscard]] static bool isAnimatable(Variant::Kind kind) noexcept;

    // Both values must have the same kind. A text reveals the end text over the start text one character at a time, like a typewriter.
    [[nodiscard]] static Variant mix(const Variant& from, const Variant& to, float t, Interpolation interpolation);

    // Returns `value` plus `times` the offset, which is how relative tweens and incremental loops move their range. A rotation turns by its offset `times` over. Texts cannot be offset.
    [[nodiscard]] static Variant add(const Variant& value, const Variant& offset, float times = 1.0F);

    // Returns the offset from start to end, the inverse of `add`.
    [[nodiscard]] static Variant difference(const Variant& end, const Variant& start);

    // Measures how far apart the values are, which is how speed-based tweens find their duration: units for numbers and vectors, the largest channel change for colors, characters for texts and radians for rotations.
    [[nodiscard]] static float distance(const Variant& from, const Variant& to, Interpolation interpolation);

  private:
    [[nodiscard]] static std::string mixText(const std::string& from, const std::string& to, float t);
    static void requireSameKind(const Variant& first, const Variant& second);
    [[noreturn]] static void throwNoOffset();
};

} // namespace haylen::core
