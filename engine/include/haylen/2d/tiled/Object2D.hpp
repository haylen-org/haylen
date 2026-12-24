#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "haylen/2d/tiled/Properties2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tiled {

// An object of an object layer or of a tile collision group, with its template already merged in.
struct Object2D {
    enum class Shape : std::uint8_t {
        Rectangle,
        Ellipse,
        Capsule,
        Point,
        Polygon,
        Polyline,
        Text,
        Tile,
    };

    // Where the text of a text object lies across the width and the height of its object.
    enum class HorizontalAlign : std::uint8_t {
        Left,
        Center,
        Right,
        Justify,
    };

    enum class VerticalAlign : std::uint8_t {
        Top,
        Center,
        Bottom,
    };

    struct Text {
        std::string text;
        std::string fontFamily;
        float pixelSize = 16.0F;
        bool wrap = false;
        math::Color color = math::Color::black();
        bool bold = false;
        bool italic = false;
        bool underline = false;
        bool strikeout = false;
        bool kerning = true;
        HorizontalAlign horizontalAlign = HorizontalAlign::Left;
        VerticalAlign verticalAlign = VerticalAlign::Top;
    };

    std::uint32_t id = 0;
    std::string name{};
    std::string type{};
    math::Vec2 position{};
    math::Vec2 size{};
    float rotation = 0.0F;
    bool visible = true;
    float opacity = 1.0F;
    Shape shape = Shape::Rectangle;
    std::vector<math::Vec2> points{};
    std::uint32_t gid = 0;
    Text text{};
    Properties2D properties{};
    std::string templatePath{};
};

} // namespace haylen::tiled

namespace haylen::core {

template <> struct EnumNames<haylen::tiled::Object2D::Shape> : EnumTable<haylen::tiled::Object2D::Shape> {
    static constexpr std::array<Entry, 8> kNames{{{"rectangle", Value::Rectangle}, {"ellipse", Value::Ellipse}, {"capsule", Value::Capsule}, {"point", Value::Point}, {"polygon", Value::Polygon}, {"polyline", Value::Polyline}, {"text", Value::Text}, {"tile", Value::Tile}}};
};

template <> struct EnumNames<haylen::tiled::Object2D::HorizontalAlign> : EnumTable<haylen::tiled::Object2D::HorizontalAlign> {
    static constexpr std::array<Entry, 4> kNames{{{"left", Value::Left}, {"center", Value::Center}, {"right", Value::Right}, {"justify", Value::Justify}}};
};

template <> struct EnumNames<haylen::tiled::Object2D::VerticalAlign> : EnumTable<haylen::tiled::Object2D::VerticalAlign> {
    static constexpr std::array<Entry, 3> kNames{{{"top", Value::Top}, {"center", Value::Center}, {"bottom", Value::Bottom}}};
};

} // namespace haylen::core
