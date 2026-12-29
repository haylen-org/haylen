#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

class PolygonShape2D;

// A rectangle with rounded corners or an ellipse, turned around its center, which draws circles, capsules, rings and arcs too. The shader works out how much of every pixel the shape covers from its distance to the edge, so the edge fades over one pixel of the screen at any size, zoom and rotation.
struct Shape2D {
    // A rectangle rounds its corners by their radii, and an ellipse fills the bounds and leaves the radii unused.
    enum class Kind : std::uint8_t {
        Rectangle,
        Ellipse,
    };

    Kind kind = Kind::Rectangle;

    // The area of the shape before it turns.
    math::Rect2D bounds{};

    // A rounded polygon, or the morph between two, that fills the bounds in place of the rectangle or the ellipse, whose kind and radii it leaves unused. It draws whole, without a sector.
    std::shared_ptr<const PolygonShape2D> polygon{};

    // The radius of the top-left, top-right, bottom-right and bottom-left corners, each at most half the shorter side.
    std::array<float, 4> radii{};
    float rotation = 0.0F;

    // The part that draws: the sector that starts at the start angle, measured clockwise from the x axis of the shape, and turns clockwise by the sweep, where a full turn keeps the whole shape.
    float startAngle = 0.0F;
    float sweep = math::Math::kTau;
    math::Color color = math::Color::white();

    // An image stretched over the bounds under the fill color, such as a portrait in a circle or a gradient, white when empty.
    graphics::Texture texture{};

    // The part of the image that stretches over the bounds, in its pixels, such as the middle of a wide photo in a square card, or the whole image when empty. The shape draws the part as fast as a whole image, without a clip.
    math::Rect2D source{};

    // The border runs inside the edge, at most half the shorter side wide, over the fill.
    float borderWidth = 0.0F;
    math::Color borderColor = math::Color::transparent();

    // Widens the fade of the edge to this many units, centered on the edge, such as for a soft shadow.
    float softness = 0.0F;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Shape2D::Kind> : EnumTable<haylen::graphics2d::Shape2D::Kind> {
    static constexpr std::array<Entry, 2> kNames{{{"rectangle", Value::Rectangle}, {"ellipse", Value::Ellipse}}};
};

} // namespace haylen::core
