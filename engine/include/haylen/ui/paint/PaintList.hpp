#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

class Painter;
class PaintContext;
class ResolvedStyle;

// A list of drawings that a node records in one go and plays into its paint, such as the drawings that the paint function of a component kind of a script makes, so a chart, a waveform or a color wheel of an app draws in the place and the order of its node, inside the clips of the areas that scroll. Positions are in UI units from the top-left corner of the content of the node.
class PaintList final {
  public:
    // The kinds of drawings, which scripts name.
    enum class Kind : std::uint8_t {
        Shape,
        Text,
        Image,
        Line,
        Polygon,
        Box,
        Clip,
        Unclip,
    };

    // A paragraph of text that wraps inside its bounds, in a font of the theme, and without a color of its own in the text color of a part of the style of the node, at its place in the parts of the kind, or else in the text color of the theme.
    struct Text {
        math::Rect2D bounds;
        std::string text{};
        Theme::Font font = Theme::Font::Body;
        std::optional<math::Color> color{};
        std::optional<std::size_t> part{};
        Alignment align = Alignment::Start;
    };

    // A picture of the package or of a name of `ui.setImage`, fitted into its bounds with rounded corners.
    struct Image {
        math::Rect2D bounds;
        std::string image{};
        math::Color tint = math::Color::white();
        float radius = 0.0F;
    };

    // A line through points, open or closed.
    struct Line {
        std::vector<math::Vec2> points;
        float width = 1.0F;
        math::Color color = math::Color::white();
        bool closed = false;
    };

    // A filled polygon.
    struct Polygon {
        std::vector<math::Vec2> points;
        math::Color color = math::Color::white();
    };

    // The box of a part of the style of the node, at its place in the parts of the kind, with its background, border, corners and shadows as the node resolves them in its state when the list plays.
    struct Box {
        math::Rect2D bounds;
        std::size_t part = 0;
    };

    // A clip of the drawings after it to its bounds with rounded corners, until the unclip that ends it.
    struct Clip {
        math::Rect2D bounds;
        float radius = 0.0F;
    };

    struct Unclip {};

    using Drawing = std::variant<graphics2d::Shape2D, Text, Image, Line, Polygon, Box, Clip, Unclip>;

    void clear() noexcept {
        drawings.clear();
        openClips = 0;
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return drawings.size();
    }
    [[nodiscard]] bool empty() const noexcept {
        return drawings.empty();
    }

    // Adds a drawing at the end of the list. Throws `std::invalid_argument` for an unclip without a clip before it that it ends.
    void add(Drawing drawing);

    // Plays the drawings into the paint of a node, moved to the top-left corner of its content, in the parts of the style that the node resolved, and ends the clips that the list left open.
    void play(PaintContext& paintContext, Painter& painter, const ResolvedStyle& style) const;

  private:
    // Moves the points of a line or a polygon to the content of the node, into storage that the next play reuses.
    [[nodiscard]] std::span<const math::Vec2> place(const std::vector<math::Vec2>& points, math::Vec2 origin) const;

    std::vector<Drawing> drawings;
    std::size_t openClips = 0;
    mutable std::vector<math::Vec2> placed;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::PaintList::Kind> : EnumTable<ui::PaintList::Kind> {
    static constexpr std::array<Entry, 8> kNames{{{"shape", Value::Shape}, {"text", Value::Text}, {"image", Value::Image}, {"line", Value::Line}, {"polygon", Value::Polygon}, {"box", Value::Box}, {"clip", Value::Clip}, {"unclip", Value::Unclip}}};
};

} // namespace haylen::core
