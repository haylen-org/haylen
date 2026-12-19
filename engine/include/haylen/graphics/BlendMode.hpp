#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics {

// The ways a draw combines its colors with the colors already in the target. The modes from `Overlay` on mix each color with the color below it, which the blending of the GPU cannot reach, so groups alone take them: the group renders first, and its image blends with a copy of what its canvas drew below it.
class BlendMode final {
  public:
    enum class Type : std::uint8_t {
        Alpha,
        Additive,
        Multiply,
        Screen,
        Premultiplied,
        Opaque,
        Overlay,
        Darken,
        Lighten,
        ColorDodge,
        ColorBurn,
        HardLight,
        SoftLight,
        Difference,
        Exclusion,
    };

    [[nodiscard]] static bool readsBackdrop(Type mode) noexcept {
        return mode >= Type::Overlay;
    }
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<graphics::BlendMode::Type> : EnumTable<graphics::BlendMode::Type> {
    static constexpr std::array<Entry, 15> kNames{{{"alpha", Value::Alpha}, {"additive", Value::Additive}, {"multiply", Value::Multiply}, {"screen", Value::Screen}, {"premultiplied", Value::Premultiplied}, {"opaque", Value::Opaque}, {"overlay", Value::Overlay}, {"darken", Value::Darken}, {"lighten", Value::Lighten}, {"colorDodge", Value::ColorDodge}, {"colorBurn", Value::ColorBurn}, {"hardLight", Value::HardLight}, {"softLight", Value::SoftLight}, {"difference", Value::Difference}, {"exclusion", Value::Exclusion}}};
};

} // namespace haylen::core
