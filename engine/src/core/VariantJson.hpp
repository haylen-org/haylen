#pragma once

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// Turns the values of tools into JSON and back, such as the values of a style, which are JSON, for the editors of the variants of the type registry. A vector or a rotation is a list of its numbers and a color is its text `#AARRGGBB`, which read back as a list and a string.
class VariantJson final {
  public:
    // Throws `std::invalid_argument` for an object, which JSON cannot hold.
    [[nodiscard]] static Json toJson(const Variant& value);
    [[nodiscard]] static Variant fromJson(const Json& value);
};

} // namespace haylen::core
