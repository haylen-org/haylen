#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics {

// The deficiencies of color vision that the post-processing of 2D canvases and the views of 3D show or correct for.
class ColorVision final {
  public:
    // Normal vision, and red, green or blue cones that do not work.
    enum class Kind : std::uint8_t {
        Normal,
        Protanopia,
        Deuteranopia,
        Tritanopia,
    };

    // The rows of a matrix that turns a color into another.
    using Matrix = std::array<std::array<float, 3>, 3>;

    // The matrix that shows a color as the deficiency sees it, or with `correct` the one that shifts the differences that the deficiency cannot see into colors it can, for people who have it. Normal vision takes the identity.
    [[nodiscard]] static Matrix getMatrix(Kind kind, bool correct) noexcept;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::ColorVision::Kind> : EnumTable<haylen::graphics::ColorVision::Kind> {
    static constexpr std::array<Entry, 4> kNames{{
        {"normal", Value::Normal},
        {"protanopia", Value::Protanopia},
        {"deuteranopia", Value::Deuteranopia},
        {"tritanopia", Value::Tritanopia},
    }};
};

} // namespace haylen::core
