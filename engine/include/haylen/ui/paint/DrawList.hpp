#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Glass.hpp"
#include "haylen/2d/graphics/NineSlice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/2d/graphics/Stroke.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"

namespace haylen::text {
class FontFamily;
class RichText;
} // namespace haylen::text

namespace haylen::ui {

// What a node paints, as a flat list of commands in the coordinates of its layout that a `ui::Painter` records and a `ui::DrawListPlayer` replays through the 2D renderer. Clearing the list keeps its storage and the storage inside each command, so a node that records the same paint again allocates nothing.
class DrawList final {
  public:
    struct Shape {
        graphics2d::Shape shape;
        graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha;
    };

    struct Glass {
        graphics2d::Shape shape;
        graphics2d::Glass glass;
    };

    struct Box {
        math::Rect2D rect;
        graphics2d::Box2D box;
    };

    // A filled polygon, whose outline fades over a fringe one pixel wide, with its points kept in storage that the next recording of the command reuses.
    struct Polygon {
        std::vector<math::Vec2> points;
        math::Color color;
    };

    // A line through the points, whose segments meet at the joins of one stroke and whose edges fade over one pixel, joined back to its first point when it is closed, with its points kept in storage that the next recording of the command reuses.
    struct Polyline {
        std::vector<math::Vec2> points;
        float width = 1.0F;
        math::Color color;
        graphics2d::Stroke::Join join = graphics2d::Stroke::Join::Round;
        graphics2d::Stroke::Cap cap = graphics2d::Stroke::Cap::Round;
        bool closed = false;
    };

    // A text laid out once, drawn with the top left of its block at the position, with the characters it shows kept for tools that read what the UI drew.
    struct Text {
        std::shared_ptr<const text::Layout> layout;
        std::shared_ptr<text::FontFamily> family;
        std::string content;
        math::Vec2 position;
        text::Style style;
        std::vector<text::ColorRun> colors;
    };

    struct RichText {
        std::shared_ptr<text::RichText> richText;
        math::Vec2 position;
        math::Vec2 scale{1.0F, 1.0F};
        math::Color tint = math::Color::white();
    };

    struct NineSlice {
        graphics2d::NineSlice slice;
        math::Rect2D area;
        math::Color color = math::Color::white();
        float borderScale = 1.0F;
    };

    // A part of a texture, the source in its pixels, stretched over the area and multiplied by the tint.
    struct Image {
        graphics::Texture texture;
        math::Rect2D area;
        math::Rect2D source;
        math::Color tint = math::Color::white();
    };

    // A clip with rounded corners clips through a mask of its shape, and a clip that replaces the clips around it shows what it holds past the clip of the window the list draws in.
    struct PushClip {
        math::Rect2D rect;
        float radius = 0.0F;
        bool replace = false;
    };

    struct PopClip {};

    struct PushFade {
        math::Rect2D rect;
        graphics2d::Renderer2D::Fade fade;
    };

    struct PopFade {};

    // Grades the colors of what draws until the filter pops through one color matrix, as one group.
    struct PushFilter {
        graphics2d::Filter2D::ColorMatrix colors;
    };

    struct PopFilter {};

    // Where the children of the node draw, between what the node paints under them and what it paints over them.
    struct Children {};

    // Where one of the layers of the node draws.
    struct Layer {
        PaintLayer layer = PaintLayer::Highlight;
    };

    using Command = std::variant<Shape, Glass, Box, Polygon, Polyline, Text, RichText, NineSlice, Image, PushClip, PopClip, PushFade, PopFade, PushFilter, PopFilter, Children, Layer>;

    // Forgets the commands and keeps the storage they used.
    void clear() noexcept {
        used = 0;
    }
    [[nodiscard]] bool empty() const noexcept {
        return used == 0;
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return used;
    }
    [[nodiscard]] std::span<const Command> getCommands() const noexcept {
        return std::span(commands).first(used);
    }

    // Returns the place of the children marker, or the size of the list when it has none, so the children draw over everything the node paints.
    [[nodiscard]] std::size_t findChildren() const noexcept;

    // Returns whether the list places a layer itself.
    [[nodiscard]] bool hasLayer(PaintLayer layer) const noexcept;

    // Returns the area that the commands paint in the coordinates of the list, the outer shadows and the outline of boxes and the width of lines included, which the clips of the list may cut, and an empty rectangle for a list that paints nothing.
    [[nodiscard]] math::Rect2D getBounds() const;

    // Returns how many commands of a kind the list holds, such as the texts a node recorded.
    template <typename Kind> [[nodiscard]] std::size_t count() const noexcept {
        std::size_t found = 0;
        for (const Command& command : getCommands()) {
            found += std::holds_alternative<Kind>(command) ? 1U : 0U;
        }

        return found;
    }

    // Returns the next command as a command of the kind, which keeps the values and the storage a command of that kind left in its place, so the caller sets every field it records.
    template <typename Kind> [[nodiscard]] Kind& add() {
        if (used == commands.size()) {
            commands.emplace_back(std::in_place_type<Kind>);
        } else if (!std::holds_alternative<Kind>(commands[used])) {
            commands[used].template emplace<Kind>();
        }

        return std::get<Kind>(commands[used++]);
    }

  private:
    [[nodiscard]] static std::optional<math::Rect2D> getPainted(const Command& command);
    [[nodiscard]] static math::Rect2D getPainted(const Box& box);
    [[nodiscard]] static std::optional<math::Rect2D> getPainted(std::span<const math::Vec2> points, float reach);

    std::vector<Command> commands;
    std::size_t used = 0;
};

} // namespace haylen::ui
