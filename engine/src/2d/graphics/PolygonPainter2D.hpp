#pragma once

#include <optional>

#include "2d/graphics/EdgeColor2D.hpp"
#include "2d/graphics/PathTessellation2D.hpp"
#include "2d/graphics/PolygonTessellation2D.hpp"
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class PolygonShape2D;
struct RendererState2D;

// Draws the shapes, boxes and glass that take a `PolygonShape2D` as their form, from the triangles that the polygon keeps. A fill with a solid border is one mesh, a gradient shows through the mask of the polygon, a dashed border is a stroke along the outline, and the shadows of a box blur the polygon in a group.
class PolygonPainter2D final {
  public:
    PolygonPainter2D(Renderer2D& renderer2d, RendererState2D& rendererState) noexcept : renderer(renderer2d), state(rendererState) {}

    // Throws `std::invalid_argument` for a shape that keeps only a sector.
    void drawShape(const Shape2D& shape, const DrawOrder2D& order);
    void drawBox(const math::Rect2D& rect, const Box2D& box, const DrawOrder2D& order);

    // Throws `std::invalid_argument` for a shape that keeps only a sector and for a material.
    void drawGlass(const Shape2D& shape, const Glass2D& glass, const DrawOrder2D& order);

  private:
    // The bend of a glass fades inward over this many times its distance.
    static constexpr float kRefractionBand = 3.0F;

    // Where a polygon draws: its size, the transform from the corner of its area into the units of the draw, the size of a pixel and the point it stands on.
    struct Place {
        const PolygonShape2D& polygon;
        math::Vec2 size{};
        math::Transform2D placement{};
        float pixel = 1.0F;
        float standing = 0.0F;

        // The part of its texture that the fill shows, in texture coordinates.
        math::Rect2D part{0.0F, 0.0F, 1.0F, 1.0F};
    };

    // The line of a border or an outline: its width, its color or its gradient, how it breaks into dashes, and how far its outer edge lies outside the polygon.
    struct Line {
        float outer = 0.0F;
        float width = 0.0F;
        math::Color color = math::Color::transparent();
        const graphics::Gradient* gradient = nullptr;
        Box2D::BorderStyle style = Box2D::BorderStyle::Solid;
        float dash = 0.0F;
        float gap = 0.0F;

        [[nodiscard]] bool isVisible() const noexcept {
            return width > 0.0F && (gradient != nullptr || color.a > 0.0F);
        }
    };

    static void checkSweep(const Shape2D& shape);
    [[nodiscard]] Place placeShape(const Shape2D& shape) const;
    [[nodiscard]] static bool isOpaque(const math::Color& color, const graphics::Gradient* gradient) noexcept;

    // Returns the bands of a fill up to an edge at the distance, which fades over twice the half.
    [[nodiscard]] static PolygonTessellation2D::Bands getFill(float distance, float half, math::Color color, EdgeColor2D edges) noexcept;

    // Returns the bands of a fill with a solid border inside an edge at the distance, or of the border alone around a clear fill.
    [[nodiscard]] static PolygonTessellation2D::Bands getBody(float distance, float width, float half, math::Color fill, math::Color border, EdgeColor2D edges) noexcept;

    // Draw the fill, or the fill with its border, whose edges fade as the blend of the draw takes them.
    void paintFill(const Place& place, float distance, float half, math::Color color, const graphics::Texture& texture, const DrawOrder2D& order);
    void paintBody(const Place& place, float distance, float width, float half, math::Color fill, math::Color border, const DrawOrder2D& order);

    void paint(const Place& place, const PolygonTessellation2D::Bands& bands, const graphics::Texture& texture, const DrawOrder2D& order);

    // Draws the line of a border or an outline, solid, dashed or dotted, in its color or its gradient.
    void drawLine(const Place& place, const math::Rect2D& area, const Line& line, const DrawOrder2D& order);
    void strokeLine(const Place& place, const Line& line, math::Color color, const DrawOrder2D& order);
    void drawBody(const Place& place, const math::Rect2D& rect, const Box2D& box, const Line& border, const DrawOrder2D& order);

    // Covers everything around the polygon with the gradient that lies over the area, inside the open mask.
    void fillGradient(const Place& place, const math::Rect2D& area, const graphics::Gradient& gradient, float reach, const DrawOrder2D& order);

    void drawOuterShadow(const Place& place, const Box2D::Shadow& shadow, float edge, bool covered, const DrawOrder2D& order);
    void drawInnerShadow(const Place& place, const math::Rect2D& cover, const Box2D::Shadow& shadow, float edge, const DrawOrder2D& order);

    // Opens a mask whose shape draws next with its coverage alone, whatever the tint of the draws around it, and ends that shape, after which the content of the mask takes the tint again.
    void openMask(const Place& place, Renderer2D::MaskMode mode, const DrawOrder2D& order);
    void endMaskShape();

    // Returns the order of a group or a mask that stands, in a canvas sorted by y, on the point that its place stands on.
    [[nodiscard]] DrawOrder2D placeGroup(const Place& place, const DrawOrder2D& order) const;

    // Returns the order of a draw inside a group of the draw, whose canvas shows what the canvas around it shows.
    [[nodiscard]] static DrawOrder2D getInnerOrder(const DrawOrder2D& order) noexcept;

    Renderer2D& renderer;
    RendererState2D& state;
    math::Color tint = math::Color::white();
};

} // namespace haylen::graphics2d
