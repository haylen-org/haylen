#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class PolygonShape2D;

// The look of a box of the interface, such as a card, a button or a panel: a background of a color or a gradient, a border with a width and a color for each side, solid, dashed or dotted, corners with a horizontal and a vertical radius and a shape each, outer and inner shadows and an outline. The renderer draws it with exact edges that fade over one pixel at any size and zoom, and a box that only rounds its corners alike with one solid border draws as a shape.
struct Box2D {
    // A round corner follows an ellipse, a cut corner a straight line, a superellipse corner the curve of its exponent, and a continuous corner a smooth curve that leaves the sides without a kink, as the corners of app icons do, over a little more of the sides than its radius.
    enum class CornerShape : std::uint8_t {
        Round,
        Cut,
        Superellipse,
        Continuous,
    };

    enum class BorderStyle : std::uint8_t {
        Solid,
        Dashed,
        Dotted,
    };

    // Where a border lies against the rectangle of the box: inside it, centered on its edge or outside it.
    enum class BorderAlign : std::uint8_t {
        Inside,
        Center,
        Outside,
    };

    // A color, or a gradient laid over the rectangle of the box, which replaces the color.
    struct Paint {
        math::Color color = math::Color::transparent();
        std::optional<graphics::Gradient> gradient;
    };

    // The radii of a corner along the width and the height of the box, which shrink together, as the corners of a page do, when the corners of one side do not fit it. The exponent shapes a superellipse corner, where 2 is round and a larger one squarer.
    struct Corner {
        math::Vec2 radius{};
        CornerShape shape = CornerShape::Round;
        float exponent = kDefaultExponent;
    };

    // A side is black unless it names its color, as text is.
    struct Side {
        float width = 0.0F;
        math::Color color = math::Color::black();
    };

    // The sides from the top one clockwise, and a gradient laid over the rectangle of the box that replaces the colors of the sides. A dashed border fits a whole number of dashes of its length with its gaps on every side, both 3 and 2 times the widest side when they are 0, and a dotted border round dots as wide as each side, the gap as wide as the widest side when it is 0, and its gaps show the background.
    struct Border {
        std::array<Side, 4> sides{};
        std::optional<graphics::Gradient> gradient;
        BorderStyle style = BorderStyle::Solid;
        BorderAlign align = BorderAlign::Inside;
        float dash = 0.0F;
        float gap = 0.0F;
    };

    // An outer shadow falls outside the box, moved by its offset and grown by its spread, and an inner one falls inside the border from the edge, moved by its offset and moved in by its spread, each blurred by a Gaussian whose deviation is half the blur.
    struct Shadow {
        math::Vec2 offset{};
        float blur = 0.0F;
        float spread = 0.0F;
        math::Color color = math::Color::black();
        bool inset = false;
    };

    // A line around the box at its offset outside the border, whose corners follow those of the box.
    struct Outline {
        float width = 0.0F;
        math::Color color = math::Color::black();
        BorderStyle style = BorderStyle::Solid;
        float offset = 0.0F;
        float dash = 0.0F;
        float gap = 0.0F;
    };

    static constexpr float kDefaultExponent = 4.0F;
    static constexpr float kMinExponent = 1.0F;
    static constexpr float kMaxExponent = 32.0F;

    Paint background;
    Border border;

    // The corners from the top-left one clockwise.
    std::array<Corner, 4> corners{};

    // A rounded polygon, or the morph between two, that fills the rectangle in place of the box with its corners. The whole border takes the width and the color of the top side, and the shadows and the outline follow the polygon.
    std::shared_ptr<const PolygonShape2D> polygon{};

    // The shadows from the one on top, where the outer ones fall below the box and the inner ones over its background.
    std::vector<Shadow> shadows;
    Outline outline;

    // Sets one radius for both axes of every corner.
    void setRadius(float value) noexcept;

    // Sets one width and one color for every side of the border.
    void setBorder(float width, math::Color color) noexcept;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Box2D::CornerShape> : EnumTable<haylen::graphics2d::Box2D::CornerShape> {
    static constexpr std::array<Entry, 4> kNames{{{"round", Value::Round}, {"cut", Value::Cut}, {"superellipse", Value::Superellipse}, {"continuous", Value::Continuous}}};
};

template <> struct EnumNames<haylen::graphics2d::Box2D::BorderStyle> : EnumTable<haylen::graphics2d::Box2D::BorderStyle> {
    static constexpr std::array<Entry, 3> kNames{{{"solid", Value::Solid}, {"dashed", Value::Dashed}, {"dotted", Value::Dotted}}};
};

template <> struct EnumNames<haylen::graphics2d::Box2D::BorderAlign> : EnumTable<haylen::graphics2d::Box2D::BorderAlign> {
    static constexpr std::array<Entry, 3> kNames{{{"inside", Value::Inside}, {"center", Value::Center}, {"outside", Value::Outside}}};
};

} // namespace haylen::core
