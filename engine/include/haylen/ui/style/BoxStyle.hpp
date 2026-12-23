#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/style/BorderSide.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Edges.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "haylen/ui/style/Polygon.hpp"
#include "haylen/ui/style/Shadow.hpp"

namespace haylen::ui {

class Context;

// The box of a node or of a part: its background layers, border, corners, shadows, elevation and outline, and the padding, margin and sizes it takes in layout. A value that is not set comes from the layers of the style under it.
struct BoxStyle {
    // The sides of a border, each set on its own, and the stroke they share.
    struct Border {
        std::optional<BorderSide> top;
        std::optional<BorderSide> end;
        std::optional<BorderSide> bottom;
        std::optional<BorderSide> start;
        std::optional<graphics2d::Box2D::BorderStyle> style;
        std::optional<float> dash;
        std::optional<float> gap;

        // Sets every side to the same width and paint.
        void setAll(const BorderSide& side) {
            top = side;
            end = side;
            bottom = side;
            start = side;
        }

        friend bool operator==(const Border&, const Border&) = default;
    };

    // A line around the box at its offset outside the border, which follows its corners and takes no room in layout, such as the focus ring.
    struct Outline {
        float width = 0.0F;
        Style::Color color = Theme::Color::Focus;
        graphics2d::Box2D::BorderStyle style = graphics2d::Box2D::BorderStyle::Solid;
        float offset = 0.0F;

        friend bool operator==(const Outline&, const Outline&) = default;
    };

    // The background layers from the bottom one up, where the colors under the first surface layer fill the box or tint the image of the theme, and the colors over it paint over that image.
    std::optional<std::vector<Paint>> background;
    Border border;
    std::optional<graphics2d::Box2D::BorderAlign> borderAlign;
    std::optional<Corners> radius;
    std::optional<graphics2d::Box2D::CornerShape> cornerShape;
    std::optional<float> cornerExponent;

    // The polygon that the box takes as its form, whose background, border, shadows and outline then follow it in place of the corners.
    std::optional<Polygon> polygon;
    std::optional<std::vector<Shadow>> shadows;

    // A level of the elevation of the theme from 0 to 5, which casts the shadows of that level under the shadows of the box.
    std::optional<float> elevation;
    std::optional<Outline> outline;
    std::optional<Edges> padding;
    std::optional<Edges> margin;
    std::optional<float> width;
    std::optional<float> height;
    std::optional<float> minWidth;
    std::optional<float> maxWidth;
    std::optional<float> minHeight;
    std::optional<float> maxHeight;

    // The lengths that name a token of the theme, such as `space.medium` or `radius.small`, which the resolver reads from the theme of each frame, so a switch of the theme moves them.
    enum class Slot { PaddingTop, PaddingEnd, PaddingBottom, PaddingStart, MarginTop, MarginEnd, MarginBottom, MarginStart, Width, Height, MinWidth, MaxWidth, MinHeight, MaxHeight, RadiusTopStart, RadiusTopEnd, RadiusBottomEnd, RadiusBottomStart };

    static constexpr std::size_t kSlotCount = static_cast<std::size_t>(Slot::RadiusBottomStart) + 1;

    std::array<std::optional<Theme::Length>, kSlotCount> tokens{};

    static constexpr float kMaxElevation = 5.0F;

    // Sets every value that the other box sets, with the tokens of the values it sets.
    void apply(const BoxStyle& over);

    // Writes the length of the theme into every value that names a token.
    void resolveTokens(const Context& context);

    // Whether a value names a token of the theme.
    [[nodiscard]] bool hasTokens() const noexcept;

    void setToken(Slot slot, Theme::Length length) noexcept {
        tokens[static_cast<std::size_t>(slot)] = length;
    }

    // Whether the box sets a value that moves what lies around it in layout, its padding, margin, sizes or border widths, and whether it sets any value at all.
    [[nodiscard]] bool hasLayoutValues() const noexcept;
    [[nodiscard]] bool isEmpty() const noexcept;

    static void describe(core::TypeBuilder<BoxStyle>& type);

    friend bool operator==(const BoxStyle&, const BoxStyle&) = default;

  private:
    void resolveEdges(const Context& context, Edges& edges, Slot first) const;
    void overwriteTokens(const BoxStyle& over, Slot first, Slot last);

    template <typename Value> static void overwrite(std::optional<Value>& value, const std::optional<Value>& other) {
        if (other) {
            value = other;
        }
    }
};

} // namespace haylen::ui
