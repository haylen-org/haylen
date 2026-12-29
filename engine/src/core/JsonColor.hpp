#pragma once

#include <optional>

#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::core {

// Turns the colors of saved nodes into JSON and back without losing any of them.
class JsonColor final {
  public:
    // A color that eight bits a channel hold becomes the text `#AARRGGBB`, and any other one, such as a color brighter than white, an array of its red, green, blue and alpha.
    [[nodiscard]] static Json write(const math::Color& color);

    // Reads both forms, and the text `#RRGGBB` as an opaque color. Returns nothing for any other value.
    [[nodiscard]] static std::optional<math::Color> read(const Json& value);
};

} // namespace haylen::core
