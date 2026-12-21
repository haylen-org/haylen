#pragma once

#include <optional>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ui {

// Turns the values of tools into JSON and back, such as the values of a style, which are JSON, for the editors of the variants of the type registry. A vector or a rotation is a list of its numbers and a color is its text `#AARRGGBB`, which read back as a list and a string.
class VariantJson final {
  public:
    // Throws `std::invalid_argument` for an object, which JSON cannot hold.
    [[nodiscard]] static core::Json toJson(const core::Variant& value);
    [[nodiscard]] static core::Variant fromJson(const core::Json& value);

    // Reads a value for the editors of a type of the inspector: a boolean, an integer, a number or a string for those types and a string for `choice`, the text of a color for `color`, a list of two, three or four numbers for the vectors and `quat`, and any other value by its own shape. Returns nothing for a value that the type does not take.
    [[nodiscard]] static std::optional<core::Variant> fromJson(const core::Json& value, std::string_view type);

  private:
    [[nodiscard]] static std::optional<core::Variant> readVector(const core::Json& value, core::Variant::Kind kind);
};

} // namespace haylen::ui
