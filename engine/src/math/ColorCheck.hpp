#pragma once

#include <span>
#include <string_view>

#include "haylen/math/Color.hpp"

namespace haylen::math {

// The one check of the colors that an app gives the engine, whose channels may lie above 1 for light but must be finite, since a channel that is not a number spreads over every pixel that blends with it.
class ColorCheck final {
  public:
    // Throws `std::invalid_argument` for a color that is not finite, with a sentence that names the property as the person writes it and what holds it, such as `baseColor` of `a material`.
    static void check(const Color& color, std::string_view property, std::string_view owner);
    static void check(std::span<const Color> colors, std::string_view property, std::string_view owner);
};

} // namespace haylen::math
