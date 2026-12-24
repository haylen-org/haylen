#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::core {

// Turns floats into the numbers of JSON documents and back. A float widened to double as it is prints every digit of its binary value, so this returns the double that prints with the shortest decimal form of the float instead: 0.6F becomes 0.6 and not 0.6000000238418579.
class JsonNumber final {
  public:
    [[nodiscard]] static double fromFloat(float value) noexcept;

    // Whether the number rounds to a float, which the shortest form of the largest float does too, although it lies a little above it.
    [[nodiscard]] static bool fitsFloat(double number) noexcept;

    // Reads a number of a JSON document as a float, so every float that `fromFloat` wrote reads back the same, the largest one included, whose shortest form lies a little above it. A number that rounds past the range of floats throws `std::invalid_argument`, since converting it is undefined, and a value that is not a number throws the type error of the JSON library.
    [[nodiscard]] static float toFloat(const Json& value);

    // Reads the number of a key of an object as a float, or returns the fallback when the object lacks the key.
    [[nodiscard]] static float toFloat(const Json& object, std::string_view key, float fallback);

    // The whole number that the value holds, or nothing for any other value and for one that 64 bits do not hold. A whole number may be written with a fraction of zero, such as `3.0`, as the numbers that other tools write often are.
    [[nodiscard]] static std::optional<std::int64_t> toWhole(const Json& value);

  private:
    // The magnitude from which a double rounds to infinity as a float, half a step past the largest float.
    static constexpr double kRoundingLimit = 0x1.ffffffp+127;
};

} // namespace haylen::core
