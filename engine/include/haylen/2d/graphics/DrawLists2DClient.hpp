// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `66d0e21ff67df87bea28b22b9a685de6b200a73be4264c794b45bd52b48eef8f`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics2d {

// The client of the service `haylen.graphics2d.DrawLists2D`, which calls the table of its provider. The draw lists of plugins, each a command buffer of 2D draws in units of the canvas that draws it, kept until it is released or its owner ends. A list records once and draws every frame through `Canvases2D.draw` until what it draws changes, and clearing it keeps its storage, so a list that records the same draws again allocates nothing.
class DrawLists2DClient final {
  public:
    // The outline of a shape.
    enum class ShapeKind : std::uint32_t {
        Rectangle,
        Ellipse,
    };

    // How a draw mixes with what lies below it.
    enum class Blend : std::uint32_t {
        Alpha,
        Additive,
        Multiply,
        Screen,
        Premultiplied,
        Erase,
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

    // How the segments of a line meet.
    enum class Join : std::uint32_t {
        Miter,
        Round,
        Bevel,
    };

    // How a line that is not closed ends.
    enum class Cap : std::uint32_t {
        Butt,
        Round,
        Square,
    };

    // What lies inside the outlines of a path that cross, overlap or hold each other.
    enum class FillRule : std::uint32_t {
        NonZero,
        EvenOdd,
    };

    // How the texture of a line follows its length.
    enum class TextureMode : std::uint32_t {
        Stretch,
        Tile,
    };

    // The curve of the corners of a box.
    enum class CornerShape : std::uint32_t {
        Round,
        Cut,
        Superellipse,
        Continuous,
    };

    // How a border or an outline draws.
    enum class BorderStyle : std::uint32_t {
        Solid,
        Dashed,
        Dotted,
    };

    // Where the border of a box lies against its rectangle.
    enum class BorderAlign : std::uint32_t {
        Inside,
        Center,
        Outside,
    };

    // Where the position of a pixel along a progressive blur comes from.
    enum class BlurKind : std::uint32_t {
        Linear,
        Radial,
        Map,
    };

    // What a progressive blur does at the edges of the shape.
    enum class BlurEdge : std::uint32_t {
        Unbounded,
        Bounded,
    };

    // Where each line of a block of text stands.
    enum class TextAlignment : std::uint32_t {
        Start,
        End,
        Left,
        Center,
        Right,
        Fill,
    };

    // How a list is made.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Options";

        std::uint32_t capacity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DOptions toC(const Options& value) noexcept {
            HaylenGraphics2DDrawLists2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.capacity = value.capacity;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics2DDrawLists2DOptions& value) noexcept {
            Options result;
            result.capacity = value.capacity;
            result.next = value.header.next;
            return result;
        }
    };

    // A rectangle with rounded corners or an ellipse, turned around its center, whose edge fades over one pixel of the screen at any size, zoom and rotation, such as a circle, a capsule, a ring or an arc, or a rounded polygon.
    struct Shape {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SHAPE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Shape";

        DrawLists2DClient::ShapeKind kind{};
        haylen::math::Rect2D bounds{};
        haylen::math::Vec4 radii{};
        float rotation{};
        float startAngle{};
        float sweep{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        float borderWidth{};
        haylen::math::Color borderColor{0.0F, 0.0F, 0.0F, 0.0F};
        float softness{};
        DrawLists2DClient::Blend blend{};
        HaylenHandle polygon{};
        HaylenHandle material{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DShape toC(const Shape& value) noexcept {
            HaylenGraphics2DDrawLists2DShape result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.radii = haylen::core::ContractValues::toC(value.radii);
            result.rotation = value.rotation;
            result.startAngle = value.startAngle;
            result.sweep = value.sweep;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.borderWidth = value.borderWidth;
            result.borderColor = haylen::core::ContractValues::toC(value.borderColor);
            result.softness = value.softness;
            result.blend = static_cast<std::uint32_t>(value.blend);
            result.polygon = value.polygon;
            result.material = value.material;
            return result;
        }
        [[nodiscard]] static Shape fromC(const HaylenGraphics2DDrawLists2DShape& value) noexcept {
            Shape result;
            result.kind = static_cast<DrawLists2DClient::ShapeKind>(value.kind);
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.radii = haylen::core::ContractValues::fromC(value.radii);
            result.rotation = value.rotation;
            result.startAngle = value.startAngle;
            result.sweep = value.sweep;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.borderWidth = value.borderWidth;
            result.borderColor = haylen::core::ContractValues::fromC(value.borderColor);
            result.softness = value.softness;
            result.blend = static_cast<DrawLists2DClient::Blend>(value.blend);
            result.polygon = value.polygon;
            result.material = value.material;
            result.next = value.header.next;
            return result;
        }
    };

    // The radius of a progressive blur at a position.
    struct BlurStop {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_STOP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.BlurStop";

        float offset{};
        float radius{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DBlurStop toC(const BlurStop& value) noexcept {
            HaylenGraphics2DDrawLists2DBlurStop result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.offset = value.offset;
            result.radius = value.radius;
            return result;
        }
        [[nodiscard]] static BlurStop fromC(const HaylenGraphics2DDrawLists2DBlurStop& value) noexcept {
            BlurStop result;
            result.offset = value.offset;
            result.radius = value.radius;
            result.next = value.header.next;
            return result;
        }
    };

    // How the radius of a blur changes over a shape. Its points are shares of the bounds of the shape, from (0, 0) at the top left to (1, 1) at the bottom right.
    struct BlurMap {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BLUR_MAP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.BlurMap";

        DrawLists2DClient::BlurKind kind{};
        DrawLists2DClient::BlurEdge edge{};
        haylen::math::Vec2 from{};
        haylen::math::Vec2 to{};
        haylen::math::Vec2 center{};
        haylen::math::Vec2 reach{};
        std::span<const HaylenGraphics2DDrawLists2DBlurStop> stops{};
        std::string_view plugin{};
        std::string_view stream{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DBlurMap toC(const BlurMap& value) noexcept {
            HaylenGraphics2DDrawLists2DBlurMap result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.edge = static_cast<std::uint32_t>(value.edge);
            result.from = haylen::core::ContractValues::toC(value.from);
            result.to = haylen::core::ContractValues::toC(value.to);
            result.center = haylen::core::ContractValues::toC(value.center);
            result.reach = haylen::core::ContractValues::toC(value.reach);
            result.stops = value.stops.data();
            result.stopsCount = value.stops.size();
            result.plugin = haylen::core::ContractValues::toC(value.plugin);
            result.stream = haylen::core::ContractValues::toC(value.stream);
            return result;
        }
        [[nodiscard]] static BlurMap fromC(const HaylenGraphics2DDrawLists2DBlurMap& value) noexcept {
            BlurMap result;
            result.kind = static_cast<DrawLists2DClient::BlurKind>(value.kind);
            result.edge = static_cast<DrawLists2DClient::BlurEdge>(value.edge);
            result.from = haylen::core::ContractValues::fromC(value.from);
            result.to = haylen::core::ContractValues::fromC(value.to);
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.reach = haylen::core::ContractValues::fromC(value.reach);
            result.stops = value.stopsCount == 0 ? std::span<const HaylenGraphics2DDrawLists2DBlurStop>() : std::span<const HaylenGraphics2DDrawLists2DBlurStop>(value.stops, value.stopsCount);
            result.plugin = haylen::core::ContractValues::fromC(value.plugin);
            result.stream = haylen::core::ContractValues::fromC(value.stream);
            result.next = value.header.next;
            return result;
        }
    };

    // How a glass shape shows what its canvas and the canvases before it drew behind it in this frame.
    struct Glass {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_GLASS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Glass";

        float blur{};
        float saturation{};
        float brightness{};
        std::span<const float> colors{};
        haylen::math::Color tint{0.0F, 0.0F, 0.0F, 0.0F};
        float rim{};
        float rimWidth{};
        float refraction{};
        DrawLists2DClient::BlurMap blurMap{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DGlass toC(const Glass& value) noexcept {
            HaylenGraphics2DDrawLists2DGlass result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.blur = value.blur;
            result.saturation = value.saturation;
            result.brightness = value.brightness;
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            result.tint = haylen::core::ContractValues::toC(value.tint);
            result.rim = value.rim;
            result.rimWidth = value.rimWidth;
            result.refraction = value.refraction;
            result.blurMap = DrawLists2DClient::BlurMap::toC(value.blurMap);
            return result;
        }
        [[nodiscard]] static Glass fromC(const HaylenGraphics2DDrawLists2DGlass& value) noexcept {
            Glass result;
            result.blur = value.blur;
            result.saturation = value.saturation;
            result.brightness = value.brightness;
            result.colors = value.colorsCount == 0 ? std::span<const float>() : std::span<const float>(value.colors, value.colorsCount);
            result.tint = haylen::core::ContractValues::fromC(value.tint);
            result.rim = value.rim;
            result.rimWidth = value.rimWidth;
            result.refraction = value.refraction;
            result.blurMap = DrawLists2DClient::BlurMap::fromC(value.blurMap);
            result.next = value.header.next;
            return result;
        }
    };

    // A shadow of a box, blurred by a Gaussian whose deviation is half the blur.
    struct Shadow {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_SHADOW_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Shadow";

        haylen::math::Vec2 offset{};
        float blur{};
        float spread{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        bool inset{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DShadow toC(const Shadow& value) noexcept {
            HaylenGraphics2DDrawLists2DShadow result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.offset = haylen::core::ContractValues::toC(value.offset);
            result.blur = value.blur;
            result.spread = value.spread;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.inset = value.inset;
            return result;
        }
        [[nodiscard]] static Shadow fromC(const HaylenGraphics2DDrawLists2DShadow& value) noexcept {
            Shadow result;
            result.offset = haylen::core::ContractValues::fromC(value.offset);
            result.blur = value.blur;
            result.spread = value.spread;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.inset = value.inset;
            result.next = value.header.next;
            return result;
        }
    };

    // The look of a box of an interface, such as a card, a button or a panel, whose edges fade over one pixel at any size and zoom.
    struct Box {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_BOX_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Box";

        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Vec4 radii{};
        DrawLists2DClient::CornerShape corner{};
        float exponent{};
        haylen::math::Vec4 borderWidths{};
        haylen::math::Color borderColor{0.0F, 0.0F, 0.0F, 0.0F};
        DrawLists2DClient::BorderStyle borderStyle{};
        DrawLists2DClient::BorderAlign borderAlign{};
        float dash{};
        float gap{};
        float outlineWidth{};
        haylen::math::Color outlineColor{0.0F, 0.0F, 0.0F, 0.0F};
        float outlineOffset{};
        std::span<const HaylenGraphics2DDrawLists2DShadow> shadows{};
        HaylenHandle polygon{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DBox toC(const Box& value) noexcept {
            HaylenGraphics2DDrawLists2DBox result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.radii = haylen::core::ContractValues::toC(value.radii);
            result.corner = static_cast<std::uint32_t>(value.corner);
            result.exponent = value.exponent;
            result.borderWidths = haylen::core::ContractValues::toC(value.borderWidths);
            result.borderColor = haylen::core::ContractValues::toC(value.borderColor);
            result.borderStyle = static_cast<std::uint32_t>(value.borderStyle);
            result.borderAlign = static_cast<std::uint32_t>(value.borderAlign);
            result.dash = value.dash;
            result.gap = value.gap;
            result.outlineWidth = value.outlineWidth;
            result.outlineColor = haylen::core::ContractValues::toC(value.outlineColor);
            result.outlineOffset = value.outlineOffset;
            result.shadows = value.shadows.data();
            result.shadowsCount = value.shadows.size();
            result.polygon = value.polygon;
            return result;
        }
        [[nodiscard]] static Box fromC(const HaylenGraphics2DDrawLists2DBox& value) noexcept {
            Box result;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.radii = haylen::core::ContractValues::fromC(value.radii);
            result.corner = static_cast<DrawLists2DClient::CornerShape>(value.corner);
            result.exponent = value.exponent;
            result.borderWidths = haylen::core::ContractValues::fromC(value.borderWidths);
            result.borderColor = haylen::core::ContractValues::fromC(value.borderColor);
            result.borderStyle = static_cast<DrawLists2DClient::BorderStyle>(value.borderStyle);
            result.borderAlign = static_cast<DrawLists2DClient::BorderAlign>(value.borderAlign);
            result.dash = value.dash;
            result.gap = value.gap;
            result.outlineWidth = value.outlineWidth;
            result.outlineColor = haylen::core::ContractValues::fromC(value.outlineColor);
            result.outlineOffset = value.outlineOffset;
            result.shadows = value.shadowsCount == 0 ? std::span<const HaylenGraphics2DDrawLists2DShadow>() : std::span<const HaylenGraphics2DDrawLists2DShadow>(value.shadows, value.shadowsCount);
            result.polygon = value.polygon;
            result.next = value.header.next;
            return result;
        }
    };

    // How a line through points draws, whose edges fade over one pixel.
    struct Line {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_LINE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Line";

        float width{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        DrawLists2DClient::Join join{};
        DrawLists2DClient::Cap cap{};
        bool closed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DLine toC(const Line& value) noexcept {
            HaylenGraphics2DDrawLists2DLine result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.join = static_cast<std::uint32_t>(value.join);
            result.cap = static_cast<std::uint32_t>(value.cap);
            result.closed = value.closed;
            return result;
        }
        [[nodiscard]] static Line fromC(const HaylenGraphics2DDrawLists2DLine& value) noexcept {
            Line result;
            result.width = value.width;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.join = static_cast<DrawLists2DClient::Join>(value.join);
            result.cap = static_cast<DrawLists2DClient::Cap>(value.cap);
            result.closed = value.closed;
            result.next = value.header.next;
            return result;
        }
    };

    // How the inside of a path draws, whose outlines all close.
    struct PathFill {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_PATH_FILL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.PathFill";

        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        DrawLists2DClient::FillRule fillRule{};
        HaylenHandle texture{};
        haylen::math::Vec2 position{};
        float rotation{};
        haylen::math::Vec2 scale{};
        DrawLists2DClient::Blend blend{};
        HaylenHandle material{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DPathFill toC(const PathFill& value) noexcept {
            HaylenGraphics2DDrawLists2DPathFill result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.fillRule = static_cast<std::uint32_t>(value.fillRule);
            result.texture = value.texture;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::toC(value.scale);
            result.blend = static_cast<std::uint32_t>(value.blend);
            result.material = value.material;
            return result;
        }
        [[nodiscard]] static PathFill fromC(const HaylenGraphics2DDrawLists2DPathFill& value) noexcept {
            PathFill result;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.fillRule = static_cast<DrawLists2DClient::FillRule>(value.fillRule);
            result.texture = value.texture;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.blend = static_cast<DrawLists2DClient::Blend>(value.blend);
            result.material = value.material;
            result.next = value.header.next;
            return result;
        }
    };

    // How the outlines of a path draw as lines, each closed where the path closes it.
    struct PathStroke {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_PATH_STROKE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.PathStroke";

        float width{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        DrawLists2DClient::Join join{};
        DrawLists2DClient::Cap cap{};
        float miterLimit{};
        HaylenHandle texture{};
        DrawLists2DClient::TextureMode textureMode{};
        float textureLength{};
        std::span<const float> dashes{};
        float dashOffset{};
        haylen::math::Vec2 position{};
        float rotation{};
        haylen::math::Vec2 scale{};
        DrawLists2DClient::Blend blend{};
        HaylenHandle material{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DPathStroke toC(const PathStroke& value) noexcept {
            HaylenGraphics2DDrawLists2DPathStroke result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.join = static_cast<std::uint32_t>(value.join);
            result.cap = static_cast<std::uint32_t>(value.cap);
            result.miterLimit = value.miterLimit;
            result.texture = value.texture;
            result.textureMode = static_cast<std::uint32_t>(value.textureMode);
            result.textureLength = value.textureLength;
            result.dashes = value.dashes.data();
            result.dashesCount = value.dashes.size();
            result.dashOffset = value.dashOffset;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::toC(value.scale);
            result.blend = static_cast<std::uint32_t>(value.blend);
            result.material = value.material;
            return result;
        }
        [[nodiscard]] static PathStroke fromC(const HaylenGraphics2DDrawLists2DPathStroke& value) noexcept {
            PathStroke result;
            result.width = value.width;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.join = static_cast<DrawLists2DClient::Join>(value.join);
            result.cap = static_cast<DrawLists2DClient::Cap>(value.cap);
            result.miterLimit = value.miterLimit;
            result.texture = value.texture;
            result.textureMode = static_cast<DrawLists2DClient::TextureMode>(value.textureMode);
            result.textureLength = value.textureLength;
            result.dashes = value.dashesCount == 0 ? std::span<const float>() : std::span<const float>(value.dashes, value.dashesCount);
            result.dashOffset = value.dashOffset;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.blend = static_cast<DrawLists2DClient::Blend>(value.blend);
            result.material = value.material;
            result.next = value.header.next;
            return result;
        }
    };

    // How a block of text draws.
    struct Text {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_TEXT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Text";

        std::string_view family{};
        float size{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Vec2 position{};
        float maxWidth{};
        bool bold{};
        bool italic{};
        DrawLists2DClient::TextAlignment align{};
        float lineSpacing{};
        float outlineWidth{};
        haylen::math::Color outlineColor{0.0F, 0.0F, 0.0F, 0.0F};
        bool shadow{};
        haylen::math::Vec2 shadowOffset{};
        haylen::math::Color shadowColor{0.0F, 0.0F, 0.0F, 0.0F};
        float shadowBlur{};
        bool underline{};
        bool strike{};
        haylen::math::Vec2 anchor{};
        float rotation{};
        std::string_view language{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DText toC(const Text& value) noexcept {
            HaylenGraphics2DDrawLists2DText result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.family = haylen::core::ContractValues::toC(value.family);
            result.size = value.size;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.maxWidth = value.maxWidth;
            result.bold = value.bold;
            result.italic = value.italic;
            result.align = static_cast<std::uint32_t>(value.align);
            result.lineSpacing = value.lineSpacing;
            result.outlineWidth = value.outlineWidth;
            result.outlineColor = haylen::core::ContractValues::toC(value.outlineColor);
            result.shadow = value.shadow;
            result.shadowOffset = haylen::core::ContractValues::toC(value.shadowOffset);
            result.shadowColor = haylen::core::ContractValues::toC(value.shadowColor);
            result.shadowBlur = value.shadowBlur;
            result.underline = value.underline;
            result.strike = value.strike;
            result.anchor = haylen::core::ContractValues::toC(value.anchor);
            result.rotation = value.rotation;
            result.language = haylen::core::ContractValues::toC(value.language);
            return result;
        }
        [[nodiscard]] static Text fromC(const HaylenGraphics2DDrawLists2DText& value) noexcept {
            Text result;
            result.family = haylen::core::ContractValues::fromC(value.family);
            result.size = value.size;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.maxWidth = value.maxWidth;
            result.bold = value.bold;
            result.italic = value.italic;
            result.align = static_cast<DrawLists2DClient::TextAlignment>(value.align);
            result.lineSpacing = value.lineSpacing;
            result.outlineWidth = value.outlineWidth;
            result.outlineColor = haylen::core::ContractValues::fromC(value.outlineColor);
            result.shadow = value.shadow;
            result.shadowOffset = haylen::core::ContractValues::fromC(value.shadowOffset);
            result.shadowColor = haylen::core::ContractValues::fromC(value.shadowColor);
            result.shadowBlur = value.shadowBlur;
            result.underline = value.underline;
            result.strike = value.strike;
            result.anchor = haylen::core::ContractValues::fromC(value.anchor);
            result.rotation = value.rotation;
            result.language = haylen::core::ContractValues::fromC(value.language);
            result.next = value.header.next;
            return result;
        }
    };

    // How a texture draws, stretched over a rectangle, whose edges stay where its pixels end.
    struct Image {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_IMAGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Image";

        haylen::math::Rect2D area{};
        haylen::math::Rect2D source{};
        haylen::math::Color tint{0.0F, 0.0F, 0.0F, 0.0F};
        HaylenHandle material{};
        HaylenHandle normalMap{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DImage toC(const Image& value) noexcept {
            HaylenGraphics2DDrawLists2DImage result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.area = haylen::core::ContractValues::toC(value.area);
            result.source = haylen::core::ContractValues::toC(value.source);
            result.tint = haylen::core::ContractValues::toC(value.tint);
            result.material = value.material;
            result.normalMap = value.normalMap;
            return result;
        }
        [[nodiscard]] static Image fromC(const HaylenGraphics2DDrawLists2DImage& value) noexcept {
            Image result;
            result.area = haylen::core::ContractValues::fromC(value.area);
            result.source = haylen::core::ContractValues::fromC(value.source);
            result.tint = haylen::core::ContractValues::fromC(value.tint);
            result.material = value.material;
            result.normalMap = value.normalMap;
            result.next = value.header.next;
            return result;
        }
    };

    // Triangles of a texture or of plain colors.
    struct Mesh {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_MESH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Mesh";

        std::span<const HaylenVec2> points{};
        std::span<const HaylenVec2> coordinates{};
        std::span<const HaylenColor> colors{};
        std::span<const uint32_t> indices{};
        haylen::math::Color tint{0.0F, 0.0F, 0.0F, 0.0F};
        DrawLists2DClient::Blend blend{};
        bool hardEdges{};
        HaylenHandle material{};
        HaylenHandle normalMap{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DMesh toC(const Mesh& value) noexcept {
            HaylenGraphics2DDrawLists2DMesh result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.coordinates = value.coordinates.data();
            result.coordinatesCount = value.coordinates.size();
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            result.indices = value.indices.data();
            result.indicesCount = value.indices.size();
            result.tint = haylen::core::ContractValues::toC(value.tint);
            result.blend = static_cast<std::uint32_t>(value.blend);
            result.hardEdges = value.hardEdges;
            result.material = value.material;
            result.normalMap = value.normalMap;
            return result;
        }
        [[nodiscard]] static Mesh fromC(const HaylenGraphics2DDrawLists2DMesh& value) noexcept {
            Mesh result;
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.coordinates = value.coordinatesCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.coordinates, value.coordinatesCount);
            result.colors = value.colorsCount == 0 ? std::span<const HaylenColor>() : std::span<const HaylenColor>(value.colors, value.colorsCount);
            result.indices = value.indicesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.indices, value.indicesCount);
            result.tint = haylen::core::ContractValues::fromC(value.tint);
            result.blend = static_cast<DrawLists2DClient::Blend>(value.blend);
            result.hardEdges = value.hardEdges;
            result.material = value.material;
            result.normalMap = value.normalMap;
            result.next = value.header.next;
            return result;
        }
    };

    // How a video stream of a plugin draws, such as the frames of a camera, a player of video or a renderer of a plugin that hands its images to `haylen.platform.VideoStream`.
    struct Stream {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_STREAM_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Stream";

        std::string_view plugin{};
        std::string_view name{};
        haylen::math::Rect2D area{};
        haylen::math::Rect2D source{};
        haylen::math::Color tint{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DStream toC(const Stream& value) noexcept {
            HaylenGraphics2DDrawLists2DStream result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.plugin = haylen::core::ContractValues::toC(value.plugin);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.area = haylen::core::ContractValues::toC(value.area);
            result.source = haylen::core::ContractValues::toC(value.source);
            result.tint = haylen::core::ContractValues::toC(value.tint);
            return result;
        }
        [[nodiscard]] static Stream fromC(const HaylenGraphics2DDrawLists2DStream& value) noexcept {
            Stream result;
            result.plugin = haylen::core::ContractValues::fromC(value.plugin);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.area = haylen::core::ContractValues::fromC(value.area);
            result.source = haylen::core::ContractValues::fromC(value.source);
            result.tint = haylen::core::ContractValues::fromC(value.tint);
            result.next = value.header.next;
            return result;
        }
    };

    // How the draws fade out toward the edges of a rectangle, over a length inward from each edge, from the strength of that edge at the edge to nothing at the length.
    struct Fade {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_DRAW_LISTS2D_FADE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.DrawLists2D.Fade";

        haylen::math::Rect2D rect{};
        float length{};
        float left{};
        float top{};
        float right{};
        float bottom{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DDrawLists2DFade toC(const Fade& value) noexcept {
            HaylenGraphics2DDrawLists2DFade result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.rect = haylen::core::ContractValues::toC(value.rect);
            result.length = value.length;
            result.left = value.left;
            result.top = value.top;
            result.right = value.right;
            result.bottom = value.bottom;
            return result;
        }
        [[nodiscard]] static Fade fromC(const HaylenGraphics2DDrawLists2DFade& value) noexcept {
            Fade result;
            result.rect = haylen::core::ContractValues::fromC(value.rect);
            result.length = value.length;
            result.left = value.left;
            result.top = value.top;
            result.right = value.right;
            result.bottom = value.bottom;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics2d.DrawLists2D";

    DrawLists2DClient() = default;
    explicit DrawLists2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics2DDrawLists2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const DrawLists2DClient::Options& options) const {
        const HaylenGraphics2DDrawLists2DOptions optionsValue = DrawLists2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle list) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, list, failure.getError());
        failure.check(code, kName, "release");
    }

    void clear(HaylenHandle list) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clear(self, list, failure.getError());
        failure.check(code, kName, "clear");
    }

    void addShape(HaylenHandle list, const DrawLists2DClient::Shape& shape) const {
        const HaylenGraphics2DDrawLists2DShape shapeValue = DrawLists2DClient::Shape::toC(shape);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addShape(self, list, &shapeValue, failure.getError());
        failure.check(code, kName, "addShape");
    }

    void addGlass(HaylenHandle list, const DrawLists2DClient::Shape& shape, const DrawLists2DClient::Glass& glass) const {
        const HaylenGraphics2DDrawLists2DShape shapeValue = DrawLists2DClient::Shape::toC(shape);
        const HaylenGraphics2DDrawLists2DGlass glassValue = DrawLists2DClient::Glass::toC(glass);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addGlass(self, list, &shapeValue, &glassValue, failure.getError());
        failure.check(code, kName, "addGlass");
    }

    void addBox(HaylenHandle list, haylen::math::Rect2D rect, const DrawLists2DClient::Box& box) const {
        const HaylenGraphics2DDrawLists2DBox boxValue = DrawLists2DClient::Box::toC(box);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addBox(self, list, haylen::core::ContractValues::toC(rect), &boxValue, failure.getError());
        failure.check(code, kName, "addBox");
    }

    void addPolygon(HaylenHandle list, std::span<const HaylenVec2> points, haylen::math::Color color) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addPolygon(self, list, points.data(), points.size(), haylen::core::ContractValues::toC(color), failure.getError());
        failure.check(code, kName, "addPolygon");
    }

    void addPolyline(HaylenHandle list, std::span<const HaylenVec2> points, const DrawLists2DClient::Line& line) const {
        const HaylenGraphics2DDrawLists2DLine lineValue = DrawLists2DClient::Line::toC(line);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addPolyline(self, list, points.data(), points.size(), &lineValue, failure.getError());
        failure.check(code, kName, "addPolyline");
    }

    void addPathFill(HaylenHandle list, HaylenHandle path, const DrawLists2DClient::PathFill& fill) const {
        const HaylenGraphics2DDrawLists2DPathFill fillValue = DrawLists2DClient::PathFill::toC(fill);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addPathFill(self, list, path, &fillValue, failure.getError());
        failure.check(code, kName, "addPathFill");
    }

    void addPathStroke(HaylenHandle list, HaylenHandle path, const DrawLists2DClient::PathStroke& stroke) const {
        const HaylenGraphics2DDrawLists2DPathStroke strokeValue = DrawLists2DClient::PathStroke::toC(stroke);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addPathStroke(self, list, path, &strokeValue, failure.getError());
        failure.check(code, kName, "addPathStroke");
    }

    [[nodiscard]] haylen::math::Vec2 measureText(std::string_view content, const DrawLists2DClient::Text& text) const {
        const HaylenGraphics2DDrawLists2DText textValue = DrawLists2DClient::Text::toC(text);
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->measureText(self, haylen::core::ContractValues::toC(content), &textValue, &result, failure.getError());
        failure.check(code, kName, "measureText");
        return haylen::core::ContractValues::fromC(result);
    }

    void addText(HaylenHandle list, std::string_view content, const DrawLists2DClient::Text& text) const {
        const HaylenGraphics2DDrawLists2DText textValue = DrawLists2DClient::Text::toC(text);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addText(self, list, haylen::core::ContractValues::toC(content), &textValue, failure.getError());
        failure.check(code, kName, "addText");
    }

    void addImage(HaylenHandle list, HaylenHandle texture, const DrawLists2DClient::Image& image) const {
        const HaylenGraphics2DDrawLists2DImage imageValue = DrawLists2DClient::Image::toC(image);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addImage(self, list, texture, &imageValue, failure.getError());
        failure.check(code, kName, "addImage");
    }

    void addMesh(HaylenHandle list, HaylenHandle texture, const DrawLists2DClient::Mesh& mesh) const {
        const HaylenGraphics2DDrawLists2DMesh meshValue = DrawLists2DClient::Mesh::toC(mesh);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addMesh(self, list, texture, &meshValue, failure.getError());
        failure.check(code, kName, "addMesh");
    }

    void addStream(HaylenHandle list, const DrawLists2DClient::Stream& stream) const {
        const HaylenGraphics2DDrawLists2DStream streamValue = DrawLists2DClient::Stream::toC(stream);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addStream(self, list, &streamValue, failure.getError());
        failure.check(code, kName, "addStream");
    }

    void pushClip(HaylenHandle list, haylen::math::Rect2D rect, float radius) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pushClip(self, list, haylen::core::ContractValues::toC(rect), radius, failure.getError());
        failure.check(code, kName, "pushClip");
    }

    void popClip(HaylenHandle list) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->popClip(self, list, failure.getError());
        failure.check(code, kName, "popClip");
    }

    void pushFade(HaylenHandle list, const DrawLists2DClient::Fade& fade) const {
        const HaylenGraphics2DDrawLists2DFade fadeValue = DrawLists2DClient::Fade::toC(fade);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pushFade(self, list, &fadeValue, failure.getError());
        failure.check(code, kName, "pushFade");
    }

    void popFade(HaylenHandle list) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->popFade(self, list, failure.getError());
        failure.check(code, kName, "popFade");
    }

    void pushFilter(HaylenHandle list, std::span<const float> colors) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pushFilter(self, list, colors.data(), colors.size(), failure.getError());
        failure.check(code, kName, "pushFilter");
    }

    void popFilter(HaylenHandle list) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->popFilter(self, list, failure.getError());
        failure.check(code, kName, "popFilter");
    }

  private:
    const HaylenGraphics2DDrawLists2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::ShapeKind> : EnumTable<haylen::graphics2d::DrawLists2DClient::ShapeKind> {
    static constexpr std::array<Entry, 2> kNames{{{"rectangle", Value::Rectangle}, {"ellipse", Value::Ellipse}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::Blend> : EnumTable<haylen::graphics2d::DrawLists2DClient::Blend> {
    static constexpr std::array<Entry, 16> kNames{{{"alpha", Value::Alpha}, {"additive", Value::Additive}, {"multiply", Value::Multiply}, {"screen", Value::Screen}, {"premultiplied", Value::Premultiplied}, {"erase", Value::Erase}, {"opaque", Value::Opaque}, {"overlay", Value::Overlay}, {"darken", Value::Darken}, {"lighten", Value::Lighten}, {"colorDodge", Value::ColorDodge}, {"colorBurn", Value::ColorBurn}, {"hardLight", Value::HardLight}, {"softLight", Value::SoftLight}, {"difference", Value::Difference}, {"exclusion", Value::Exclusion}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::Join> : EnumTable<haylen::graphics2d::DrawLists2DClient::Join> {
    static constexpr std::array<Entry, 3> kNames{{{"miter", Value::Miter}, {"round", Value::Round}, {"bevel", Value::Bevel}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::Cap> : EnumTable<haylen::graphics2d::DrawLists2DClient::Cap> {
    static constexpr std::array<Entry, 3> kNames{{{"butt", Value::Butt}, {"round", Value::Round}, {"square", Value::Square}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::FillRule> : EnumTable<haylen::graphics2d::DrawLists2DClient::FillRule> {
    static constexpr std::array<Entry, 2> kNames{{{"nonZero", Value::NonZero}, {"evenOdd", Value::EvenOdd}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::TextureMode> : EnumTable<haylen::graphics2d::DrawLists2DClient::TextureMode> {
    static constexpr std::array<Entry, 2> kNames{{{"stretch", Value::Stretch}, {"tile", Value::Tile}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::CornerShape> : EnumTable<haylen::graphics2d::DrawLists2DClient::CornerShape> {
    static constexpr std::array<Entry, 4> kNames{{{"round", Value::Round}, {"cut", Value::Cut}, {"superellipse", Value::Superellipse}, {"continuous", Value::Continuous}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::BorderStyle> : EnumTable<haylen::graphics2d::DrawLists2DClient::BorderStyle> {
    static constexpr std::array<Entry, 3> kNames{{{"solid", Value::Solid}, {"dashed", Value::Dashed}, {"dotted", Value::Dotted}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::BorderAlign> : EnumTable<haylen::graphics2d::DrawLists2DClient::BorderAlign> {
    static constexpr std::array<Entry, 3> kNames{{{"inside", Value::Inside}, {"center", Value::Center}, {"outside", Value::Outside}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::BlurKind> : EnumTable<haylen::graphics2d::DrawLists2DClient::BlurKind> {
    static constexpr std::array<Entry, 3> kNames{{{"linear", Value::Linear}, {"radial", Value::Radial}, {"map", Value::Map}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::BlurEdge> : EnumTable<haylen::graphics2d::DrawLists2DClient::BlurEdge> {
    static constexpr std::array<Entry, 2> kNames{{{"unbounded", Value::Unbounded}, {"bounded", Value::Bounded}}};
};

template <> struct EnumNames<haylen::graphics2d::DrawLists2DClient::TextAlignment> : EnumTable<haylen::graphics2d::DrawLists2DClient::TextAlignment> {
    static constexpr std::array<Entry, 6> kNames{{{"start", Value::Start}, {"end", Value::End}, {"left", Value::Left}, {"center", Value::Center}, {"right", Value::Right}, {"fill", Value::Fill}}};
};

} // namespace haylen::core
