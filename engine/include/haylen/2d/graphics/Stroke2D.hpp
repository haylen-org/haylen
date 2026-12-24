#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics2d {

// How a line through points draws: its width and color, given once or for each point, how its segments join and its ends cap, an image stretched or repeated along its length and a pattern of dashes. The spans point at values the caller keeps until the draw returns.
struct Stroke2D {
    enum class Join : std::uint8_t {
        Miter,
        Round,
        Bevel,
    };

    enum class Cap : std::uint8_t {
        Butt,
        Round,
        Square,
    };

    enum class TextureMode : std::uint8_t {
        Stretch,
        Tile,
    };

    float width = 1.0F;

    // One width for each point, which replaces `width` and blends along each segment.
    std::span<const float> widths{};
    math::Color color = math::Color::white();

    // One color for each point, which replaces `color` and blends along each segment.
    std::span<const math::Color> colors{};
    Join join = Join::Miter;
    Cap cap = Cap::Butt;

    // A miter join longer than this many widths becomes a bevel.
    float miterLimit = 4.0F;
    bool closed = false;
    graphics::Texture texture{};
    TextureMode textureMode = TextureMode::Stretch;

    // The length one copy of the texture covers in tile mode, or the width times the aspect of the texture when 0.
    float textureLength = 0.0F;

    // Lengths drawn and left out in turn along the stroke, repeated, where a list of an odd count repeats twice to pair up, starting `dashOffset` into the pattern.
    std::span<const float> dashes{};
    float dashOffset = 0.0F;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Stroke2D::Join> : EnumTable<haylen::graphics2d::Stroke2D::Join> {
    static constexpr std::array<Entry, 3> kNames{{{"miter", Value::Miter}, {"round", Value::Round}, {"bevel", Value::Bevel}}};
};

template <> struct EnumNames<haylen::graphics2d::Stroke2D::Cap> : EnumTable<haylen::graphics2d::Stroke2D::Cap> {
    static constexpr std::array<Entry, 3> kNames{{{"butt", Value::Butt}, {"round", Value::Round}, {"square", Value::Square}}};
};

template <> struct EnumNames<haylen::graphics2d::Stroke2D::TextureMode> : EnumTable<haylen::graphics2d::Stroke2D::TextureMode> {
    static constexpr std::array<Entry, 2> kNames{{{"stretch", Value::Stretch}, {"tile", Value::Tile}}};
};

} // namespace haylen::core
