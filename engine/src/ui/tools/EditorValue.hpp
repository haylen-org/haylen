#pragma once

#include <optional>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ui {

// Reads the JSON value that an editor of a type of `PropertyEditors` gives, such as the field of a row of the inspector.
class EditorValue final {
  public:
    // A boolean, an integer, a number or a string for those types and a string for `choice`, the text of a color for `color`, a list of two, three or four numbers for the vectors and `quat`, and any other value by its own shape. Returns nothing for a value that the type does not take.
    [[nodiscard]] static std::optional<core::Variant> read(const core::Json& value, std::string_view type);

  private:
    [[nodiscard]] static std::optional<core::Variant> readVector(const core::Json& value, core::Variant::Kind kind);
};

} // namespace haylen::ui
