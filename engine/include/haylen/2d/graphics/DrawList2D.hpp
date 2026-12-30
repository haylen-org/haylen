#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/MeshVertex2D.hpp"
#include "haylen/2d/graphics/NineSlice2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::text {
class FontFamily;
class RichText;
} // namespace haylen::text

namespace haylen::graphics2d {

// A command buffer of 2D draws, which `Renderer2D::drawList` replays into the open canvas in one call, in the transforms, tints and clips that the canvas has open, such as what a node of the UI paints. A list records once and replays every frame until what it draws changes. Clearing the list keeps its storage and the storage inside each command, so a list that records the same draws again allocates nothing.
class DrawList2D final {
  public:
    struct Shape {
        graphics2d::Shape2D shape;
        graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha;
        Material2D material{};
    };

    // A material shades the pixels of the glass from the image behind it, as `haylen_backdrop` of its shader.
    struct Glass {
        graphics2d::Shape2D shape;
        graphics2d::Glass2D glass;
        graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha;
        Material2D material{};
    };

    struct Box {
        math::Rect2D rect;
        graphics2d::Box2D box;
    };

    // The path through the points of a command, whose triangles stay between the frames that replay the list, so a polygon or a line that did not change is not worked out again. A copy of a command keeps triangles of its own.
    class KeptPath final {
      public:
        // Returns the path of the points, made again only once they changed, and an empty path for points that are not finite.
        [[nodiscard]] const Path2D& follow(std::span<const math::Vec2> value, bool isClosed) const;

      private:
        mutable std::optional<Path2D> path{};
        mutable std::vector<math::Vec2> points{};
        mutable bool closed = false;
    };

    // A filled polygon, whose outline fades over a fringe one pixel wide, with its points kept in storage that the next recording of the command reuses.
    struct Polygon {
        std::vector<math::Vec2> points;
        math::Color color;
        KeptPath kept{};
    };

    // A line through the points, whose segments meet at the joins of one stroke and whose edges fade over one pixel, joined back to its first point when it is closed, with its points kept in storage that the next recording of the command reuses.
    struct Polyline {
        std::vector<math::Vec2> points;
        float width = 1.0F;
        math::Color color;
        Stroke2D::Join join = Stroke2D::Join::Round;
        Stroke2D::Cap cap = Stroke2D::Cap::Round;
        bool closed = false;
        KeptPath kept{};
    };

    // The inside of a path that its owner shares with the list, which draws it from the triangles that the path keeps, as it is when the list draws.
    struct PathFill {
        std::shared_ptr<const Path2D> path{};
        Path2D::Fill fill{};
        math::Transform2D transform{};
        graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha;
        Material2D material{};
    };

    // The outlines of a path as lines, as `PathFill` draws its inside, with the dashes of the stroke kept in storage that the next recording of the command reuses.
    struct PathStroke {
        std::shared_ptr<const Path2D> path{};
        Stroke2D stroke{};
        std::vector<float> dashes{};
        math::Transform2D transform{};
        graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha;
        Material2D material{};
    };

    // A text laid out once, drawn with the top left of its block at the position, with the family and the characters it shows kept for tools that read what a list drew.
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
        graphics2d::NineSlice2D slice;
        math::Rect2D area;
        math::Color color = math::Color::white();
        float borderScale = 1.0F;
    };

    // A part of a texture, the source in its pixels, stretched over the area and multiplied by the tint, whose edges stay where the pixels of the texture end. The tint is straight, also over the texture of a render target, whose premultiplied colors blend as the canvases left them. The normal map shares the layout of the texture and lights the image in a lit canvas, as that of `DrawOrder2D` does.
    struct Image {
        graphics::Texture texture;
        math::Rect2D area;
        math::Rect2D source;
        math::Color tint = math::Color::white();
        Material2D material{};
        graphics::Texture normalMap{};
    };

    // Triangles of a texture, or of plain colors without one, whose outline fades over one pixel unless `fadeEdges` is off, with their vertices and indices kept in storage that the next recording of the command reuses, and a normal map as an image takes one.
    struct Mesh {
        graphics::Texture texture;
        std::vector<MeshVertex2D> vertices;
        std::vector<std::uint32_t> indices;
        graphics::BlendMode::Type blend = graphics::BlendMode::Type::Alpha;
        bool fadeEdges = true;
        Material2D material{};
        graphics::Texture normalMap{};
    };

    // A clip with rounded corners clips through a mask of its shape.
    struct PushClip {
        math::Rect2D rect;
        float radius = 0.0F;
    };

    struct PopClip {};

    struct PushFade {
        math::Rect2D rect;
        Renderer2D::Fade fade;
    };

    struct PopFade {};

    // Grades the colors of what draws until the filter pops through one color matrix, as one group.
    struct PushFilter {
        Filter2D::ColorMatrix colors;
    };

    struct PopFilter {};

    // A place in the list that the renderer skips, whose value the owner of the list reads to replay the list in parts, such as where the children of a node of the UI draw.
    struct Mark {
        std::uint32_t value = 0;
    };

    using Command = std::variant<Shape, Glass, Box, Polygon, Polyline, PathFill, PathStroke, Text, RichText, NineSlice, Image, Mesh, PushClip, PopClip, PushFade, PopFade, PushFilter, PopFilter, Mark>;

    // Makes room for a count of commands at once, so recording that many allocates no room for them.
    void reserve(std::size_t count) {
        commands.reserve(count);
    }

    // Forgets the commands and keeps the storage they used.
    void clear() noexcept {
        used = 0;
        open = 0;
    }

    // Lets go of the textures of every command, those that the list keeps as storage among them, such as once what recorded the list no longer draws. A list whose commands held one forgets them all and keeps their storage. Returns whether it forgot them, so its owner records it again before it draws.
    bool releaseTextures() noexcept;
    [[nodiscard]] bool empty() const noexcept {
        return used == 0;
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return used;
    }

    // Returns whether every clip, fade and filter that the list opened ends in it.
    [[nodiscard]] bool isClosed() const noexcept {
        return open == 0;
    }
    [[nodiscard]] std::span<const Command> getCommands() const noexcept {
        return std::span(commands).first(used);
    }

    // Returns the area that the commands paint in the coordinates of the list, the outer shadows and the outline of boxes and the width of lines included, which the clips of the list may cut, and an empty rectangle for a list that paints nothing.
    [[nodiscard]] math::Rect2D getBounds() const;

    // Returns how many commands of a kind the list holds, such as the texts it records.
    template <typename Kind> [[nodiscard]] std::size_t count() const noexcept {
        std::size_t found = 0;
        for (const Command& command : getCommands()) {
            found += std::holds_alternative<Kind>(command) ? 1U : 0U;
        }

        return found;
    }

    // Returns the next command as a command of the kind, which keeps the values and the storage a command of that kind left in its place, so the caller sets every field it records.
    template <typename Kind> [[nodiscard]] Kind& add() {
        if constexpr (std::is_same_v<Kind, PushClip> || std::is_same_v<Kind, PushFade> || std::is_same_v<Kind, PushFilter>) {
            ++open;
        } else if constexpr (std::is_same_v<Kind, PopClip> || std::is_same_v<Kind, PopFade> || std::is_same_v<Kind, PopFilter>) {
            --open;
        }

        if (used == commands.size()) {
            commands.emplace_back(std::in_place_type<Kind>);
        } else if (!std::holds_alternative<Kind>(commands[used])) {
            replace<Kind>(commands[used]);
        }

        return std::get<Kind>(commands[used++]);
    }

  private:
    // The texture that a command draws, or null for a command of a kind without one.
    [[nodiscard]] static graphics::Texture* findTexture(Command& command) noexcept;

    // The normal map of a command that takes one, or null.
    [[nodiscard]] static graphics::Texture* findNormalMap(Command& command) noexcept;

    // Turns a command into one of another kind. A box that leaves its place waits in the list for the next box, so a list whose frames record boxes in turns with other commands, such as the one of a menu and then of a tooltip, keeps the storage of their shadows.
    template <typename Kind> void replace(Command& command) {
        if (Box* box = std::get_if<Box>(&command)) {
            spareBoxes.push_back(std::move(*box));
        }

        if constexpr (std::is_same_v<Kind, Box>) {
            if (!spareBoxes.empty()) {
                command.emplace<Box>(std::move(spareBoxes.back()));
                spareBoxes.pop_back();
                return;
            }
        }

        command.emplace<Kind>();
    }

    [[nodiscard]] static std::optional<math::Rect2D> getPainted(const Command& command);
    [[nodiscard]] static math::Rect2D getPainted(const Box& box);
    [[nodiscard]] static std::optional<math::Rect2D> getPainted(const Mesh& mesh);
    [[nodiscard]] static std::optional<math::Rect2D> getPainted(std::span<const math::Vec2> points, float reach);
    [[nodiscard]] static std::optional<math::Rect2D> getPainted(const Path2D& path, const math::Transform2D& transform, float reach);

    std::vector<Command> commands;
    std::vector<Box> spareBoxes;
    std::size_t used = 0;
    std::ptrdiff_t open = 0;
};

} // namespace haylen::graphics2d
