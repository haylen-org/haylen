#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/NineSlice2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"

namespace haylen::text {
class FontFamily;
class RichText;
} // namespace haylen::text

namespace haylen::ui {

// Records what a node paints into a draw list, in the coordinates of its layout, with methods named after what they draw. The transforms and tints of the nodes apply when the list replays, so the same recording serves every frame until the paint of the node changes.
class Painter final {
  public:
    // A soft shadow of a box, moved by its offset, whose edge fades over twice its size centered on the edge of the box.
    struct Shadow {
        math::Vec2 offset{};
        float size = 0.0F;
        math::Color color = math::Color::black();
    };

    // How a line through points draws: its width and color, how its segments join, how its ends cap and whether it joins its last point back to its first, as the outline of a shape does.
    struct Line {
        float width = 1.0F;
        math::Color color = math::Color::white();
        graphics2d::Stroke2D::Join join = graphics2d::Stroke2D::Join::Round;
        graphics2d::Stroke2D::Cap cap = graphics2d::Stroke2D::Cap::Round;
        bool closed = false;
    };

    // How a clip meets the clips around it: inside them, or in their place, such as a shadow or a focus ring that reaches past the area of the window it draws in.
    enum class ClipMode : std::uint8_t {
        Intersect,
        Replace,
    };

    explicit Painter(DrawList& target) noexcept : list(target) {}

    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;

    // Multiplies the alpha of every draw recorded until `popOpacity` by the opacity, after those pushed before it, such as a part that fades in. Throws `std::length_error` past `kMaxOpacities` levels.
    void pushOpacity(float opacity);
    void popOpacity();
    [[nodiscard]] float getOpacity() const noexcept {
        return opacity;
    }

    void drawShape(const graphics2d::Shape2D& shape);

    // Takes the shape away from what the canvas drew under it, down to transparent, so whatever lies under the canvas shows there, such as a native view that the platform places under the canvas of the window.
    void eraseShape(const graphics2d::Shape2D& shape);
    void drawGlass(const graphics2d::Shape2D& shape, const graphics2d::Glass2D& glass);

    // Draws a filled polygon through the points in order, such as the arrow that points from a GUI toward what it names.
    void drawPolygon(std::span<const math::Vec2> points, math::Color color);

    // Draws one line through the points in order as one stroke of the renderer, so its segments meet at joins instead of overlapping and a translucent line shows no seam where they meet, such as the line of a chart. Fewer than two points draw nothing.
    void drawPolyline(std::span<const math::Vec2> points, const Line& line);

    // Draws a box with its background, border, corners, shadows and outline through the box program of the renderer.
    void drawBox(const math::Rect2D& rect, const graphics2d::Box2D& box);

    // Draws a box with the radii of the corners, from the top left one clockwise, and the polygon given here in place of its own, so a style draws at the size of each node without a copy of its box.
    void drawBox(const math::Rect2D& rect, const graphics2d::Box2D& box, const std::array<math::Vec2, 4>& radii, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon);

    // Draws the box of a surface that floats over the GUIs, such as a menu. Its shadows, its outline and a border outside its edge show past the clip of the window it draws in, while a box that lies among others, such as a card in an area that scrolls, stays inside the clips around it with `drawBox`.
    void drawFloatingBox(const math::Rect2D& rect, const graphics2d::Box2D& box, const std::array<math::Vec2, 4>& radii, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon);

    // Draws the shadows of a box whose corners round by the radius around it, and nothing under it, each clipped to its reach alone, so it shows past the clip of the window it draws in, as the shadow of a dialog does.
    void drawShadows(const math::Rect2D& bounds, float radius, std::span<const Shadow> shadows);

    // Draws the shadows around a box whose corners round by their own radii, from the top left one clockwise.
    void drawShadows(const math::Rect2D& bounds, const std::array<float, 4>& radii, std::span<const Shadow> shadows);

    // Draws a border of the width inside a rectangle whose corners round by the radius.
    void drawOutline(const math::Rect2D& bounds, float radius, float width, math::Color color);

    // Draws a text that a family laid out in the style, with the top left of its block at the position, and the characters that the runs of colors cover in their colors, as the syntax colors of code.
    void drawText(std::shared_ptr<const text::Layout> layout, std::shared_ptr<text::FontFamily> family, std::string_view content, math::Vec2 position, const text::Style& style, std::span<const text::ColorRun> colors = {});
    void drawRichText(std::shared_ptr<text::RichText> richText, math::Vec2 position, math::Color tint = math::Color::white());

    // Draws a part of a texture, the source in its pixels or the whole texture when empty, over the area, with corners that round by the radius.
    void drawImage(const graphics::Texture& texture, const math::Rect2D& area, math::Color tint = math::Color::white(), math::Rect2D source = {}, float radius = 0.0F);
    void drawNineSlice(const graphics2d::NineSlice2D& slice, const math::Rect2D& area, math::Color color, float borderScale);

    // Draws a draw list that its owner keeps with its origin at the point, as the list is in each frame that shows the node, so a list that its owner records again, such as a chart, shows without a new paint of the node. The owner leaves no clip, fade or filter of the list open.
    void drawList(std::shared_ptr<const graphics2d::DrawList2D> draws, math::Vec2 origin);

    // Clips what follows until `popClip`, through a mask of its shape when its corners round. A clip that replaces the clips around it needs no clip of the list open around it, and the list closes every clip and fade it opens before its children draw.
    void pushClip(const math::Rect2D& rect, float radius = 0.0F, ClipMode mode = ClipMode::Intersect);
    void popClip();

    // Fades the alpha of what follows until `popFade` out toward the edges of the rectangle.
    void pushFade(const math::Rect2D& rect, const graphics2d::Renderer2D::Fade& edges);
    void popFade();

    // Grades the colors of what draws until `popFilter` through the color matrix, such as one that shows one channel of an image as gray. What a filter holds takes no clip, fade or children of its own and opens none around it.
    void pushFilter(const graphics2d::Filter2D::ColorMatrix& colors);
    void popFilter();

    // Marks where the children of the node draw. Throws `std::logic_error` while a clip, a fade or a filter of the list is open or when the children already have their place.
    void drawChildren();

    // Marks where a layer of the node draws. Without a mark, the highlight draws under the paint of the node, and the selection, the caret and the focus ring over it, before its children.
    void drawLayer(PaintLayer layer);

  private:
    static constexpr std::size_t kMaxOpacities = 8;

    // How far a shadow shows past the edge that casts it, in sizes of the shadow: three deviations of a blur whose deviation is half its size.
    static constexpr float kShadowReach = 1.5F;

    [[nodiscard]] math::Color applyOpacity(math::Color color) const noexcept {
        return color.withAlpha(color.a * opacity);
    }

    void recordShape(const graphics2d::Shape2D& shape, graphics::BlendMode::Type blend);
    [[nodiscard]] graphics2d::Box2D& recordBox(const math::Rect2D& rect, const graphics2d::Box2D& box);
    void recordShadow(const math::Rect2D& bounds, const std::array<float, 4>& radii, const Shadow& shadow);
    [[nodiscard]] static math::Rect2D getReach(const math::Rect2D& rect, const graphics2d::Box2D& box) noexcept;
    [[nodiscard]] static math::Rect2D getReach(const math::Rect2D& rect, const graphics2d::Box2D::Shadow& shadow) noexcept;
    void requireNoFilter() const;

    DrawList& list;
    std::array<float, kMaxOpacities> opacities{};
    std::size_t opacityDepth = 0;
    float opacity = 1.0F;
    std::size_t openClips = 0;
    std::size_t openFades = 0;
    std::size_t openFilters = 0;
    bool replacing = false;
    bool childrenPlaced = false;
};

} // namespace haylen::ui
