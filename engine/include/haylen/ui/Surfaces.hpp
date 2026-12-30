#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/2d/graphics/NineSlice2D.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"

namespace haylen::ui {

class Painter;

// Paints theme surfaces, shapes and pictures into the draw list of a painter. A surface uses the theme image when the theme has one, and otherwise a rounded rectangle in the flat colors, drawn like every curve of the UI as a shape whose edges fade over one pixel of the screen.
class Surfaces final {
  public:
    // Paints a surface, whose flat colors round every corner by the radius, with the border inside the same edge.
    static void draw(Painter& painter, Context& context, Theme::Surface role, const math::Rect2D& bounds, math::Color fill, std::optional<math::Color> border = std::nullopt, float radius = -1.0F);

    // Draws the resolved box of a node or of a part: the framed image of its theme surface in its background color when it has one, with its image cover painted over it inside the corners of the box, a shape when it only rounds its corners alike with one solid border inside its edge, as the surfaces of the built-in themes do, and otherwise a box with every value of its style.
    static void drawBox(Painter& painter, Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& part);

    // Draws the box with a polygon as its form, or with its corners for null, whatever polygon its style names.
    static void drawBox(Painter& painter, Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& part, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon);

    // Draws the resolved box of a part that floats over the GUIs in a pane of its own, such as the popup of a menu, as `drawBox` does but with its shadows and its outline showing past the clip of the pane, as `drawShadow` shows the shadow of a surface that the theme alone paints. Every surface that floats draws through one of the two.
    static void drawFloatingBox(Painter& painter, Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& part);

    // Draws a surface whose corners round by their own radii, each at most half the shorter side, top-left first and clockwise.
    static void draw(Painter& painter, Context& context, Theme::Surface role, const math::Rect2D& bounds, math::Color fill, std::optional<math::Color> border, const std::array<float, 4>& radii);

    // Fills a rectangle whose corners round by the radius, up to half its shorter side, such as the highlight of a row.
    static void fill(Painter& painter, const math::Rect2D& bounds, math::Color color, float radius);

    // Fills a rectangle whose corners round by their own radii, each at most half the shorter side, top-left first and clockwise.
    static void fill(Painter& painter, const math::Rect2D& bounds, math::Color color, const std::array<float, 4>& radii);

    // Draws a border of the width inside a rectangle whose corners round by the radius, up to half its shorter side, such as the outline of the target of a drag.
    static void outline(Painter& painter, const math::Rect2D& bounds, math::Color color, float radius, float width);

    // Paints a surface of glass with the look of the theme, the theme `glass` color as its tint and the border inside its edge, over what lies behind it. A theme whose glass color is opaque, as reduced transparency makes it, paints a plain surface of that color instead, which shows nothing behind it.
    static void drawGlass(Painter& painter, Context& context, const math::Rect2D& bounds, std::optional<math::Color> border, float radius);

    // Paints the soft shadow of the theme around a floating surface, such as a dialog or a menu, reaching past the clip of its pane. Nothing of it lies under the surface, so a surface that fades in or that shows what lies behind it never shows its own shadow. A lift below one casts a smaller, nearer and lighter shadow for a surface that floats lower.
    static void drawShadow(Painter& painter, Context& context, const math::Rect2D& bounds, float radius, float lift = 1.0F);

    // Paints the soft shadow of the theme around a floating surface whose corners round by their own radii, from the top left one clockwise.
    static void drawShadow(Painter& painter, Context& context, const math::Rect2D& bounds, const std::array<float, 4>& radii, float lift = 1.0F);

    // Returns the radii of a rectangle that rounds every corner alike, from the top-left one clockwise.
    [[nodiscard]] static std::array<float, 4> getRadii(float radius) noexcept;

    // Returns the radius of a rounded rectangle inside a rounded container, an inset away from its edges, so the two curves stay parallel.
    [[nodiscard]] static float getInnerRadius(float radius, float inset) noexcept;

    [[nodiscard]] static math::Insets getPadding(Context& context, Theme::Surface role);

    // Returns how far the frame of a surface reaches into its bounds: the padding of its image, or the border of its flat colors.
    [[nodiscard]] static math::Insets getFrame(Context& context, Theme::Surface role);

    static void drawNineSlice(Painter& painter, Context& context, const Theme::Image& image, const math::Rect2D& bounds, math::Color fill);

    // A nine-slice ready to draw and the scale of its borders.
    struct Frame {
        graphics2d::NineSlice2D slice;
        float scale = 1.0F;
    };

    // Returns the nine-slice of an SVG surface from the raster that covers the pixels of its borders at the density of the screen, or an empty slice while the raster loads.
    [[nodiscard]] static Frame rasterSlice(Context& context, const Theme::Image& image);

  private:
    // Where a box lies: among the nodes, inside the clips around it, or over them in a pane of its own.
    enum class Place : std::uint8_t {
        Among,
        Floating,
    };

    static void paintBox(Painter& painter, Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& part, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon, Place place);

    // Whether a box draws as a shape: a background of one color, round corners alike on both axes, every side of its border alike, solid and inside its edge, and no shadow or outline.
    [[nodiscard]] static bool isShape(const graphics2d::Box2D& box, const std::array<math::Vec2, 4>& radii, bool polygonal) noexcept;

    // The horizontal radius of each corner of a box that draws as a shape, at most half its shorter side.
    [[nodiscard]] static std::array<float, 4> getShapeRadii(const math::Rect2D& bounds, const std::array<math::Vec2, 4>& radii) noexcept;
};

} // namespace haylen::ui
