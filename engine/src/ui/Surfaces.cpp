#include "haylen/ui/Surfaces.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

// The frame draws through the 2D renderer like every other nine-slice, so its pieces lay out and sample the same way.
void Surfaces::drawNineSlice(Painter& painter, Context& context, const Theme::Image& image, const math::Rect2D& bounds, math::Color fill) {
    if (bounds.isEmpty()) {
        return;
    }

    const bool vector = !image.vector.empty();
    const Frame raster = vector ? rasterSlice(context, image) : Frame{};
    const graphics2d::NineSlice2D& slice = vector ? raster.slice : image.slice;
    if (!slice.isValid()) {
        return;
    }

    const math::Color color = image.colorize ? image.tint * fill : image.tint;
    painter.drawNineSlice(slice, bounds, color, vector ? raster.scale : image.scale);
}

// An SVG surface takes the raster that covers the pixels of its borders on the screen, with its regions moved from the units of the document to the pixels of the raster and the border scale that keeps their size, so its corners stay sharp at every density.
Surfaces::Frame Surfaces::rasterSlice(Context& context, const Theme::Image& image) {
    const math::Vec2 natural = context.getThemeImageSize(image.vector);
    if (natural.x <= 0.0F || natural.y <= 0.0F) {
        return {};
    }

    const math::Vec2 density = context.getBackend().getDensity();
    const float pixels = image.scale * std::max(density.x, density.y);
    graphics::Texture texture = context.getImageAtScale(image.vector, pixels);
    if (!texture.isValid()) {
        return {};
    }

    const math::Vec2 ratio = texture.getSize() / natural;
    graphics2d::NineSlice2D slice = image.whole ? graphics2d::NineSlice2D::fromBorders({}, {0.0F, 0.0F, natural.x, natural.y}, image.borders) : image.slice;
    for (math::Rect2D& piece : slice.pieces) {
        piece = {piece.x * ratio.x, piece.y * ratio.y, piece.width * ratio.x, piece.height * ratio.y};
    }

    slice.texture = std::move(texture);
    slice.fill = image.slice.fill;
    return {.slice = std::move(slice), .scale = image.scale / ratio.x};
}

// The border runs inside the edge of the surface, so it never reaches past its bounds and follows its corners exactly.
void Surfaces::draw(Painter& painter, Context& context, Theme::Surface role, const math::Rect2D& bounds, math::Color fill, std::optional<math::Color> border, float radius) {
    if (const Theme::Image* image = context.getSurface(role)) {
        drawNineSlice(painter, context, *image, bounds, fill);
        return;
    }

    const float rounding = std::min(radius < 0.0F ? context.getMetric(Theme::Metric::ControlRadius) : radius, std::min(bounds.width, bounds.height) * 0.5F);
    draw(painter, context, role, bounds, fill, border, getRadii(rounding));
}

void Surfaces::draw(Painter& painter, Context& context, Theme::Surface role, const math::Rect2D& bounds, math::Color fill, std::optional<math::Color> border, const std::array<float, 4>& radii) {
    if (const Theme::Image* image = context.getSurface(role)) {
        drawNineSlice(painter, context, *image, bounds, fill);
        return;
    }

    const float width = context.getMetric(Theme::Metric::BorderWidth);
    const bool bordered = border && border->a > 0.0F && width > 0.0F;
    if (fill.a <= 0.0F && !bordered) {
        return;
    }

    const graphics2d::Shape2D shape{.bounds = bounds, .radii = radii, .color = fill, .borderWidth = bordered ? width : 0.0F, .borderColor = bordered ? *border : math::Color::transparent()};
    painter.drawShape(shape);
}

void Surfaces::drawBox(Painter& painter, Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& part) {
    paintBox(painter, context, bounds, part, part.box.polygon, Place::Among);
}

void Surfaces::drawBox(Painter& painter, Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& part, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon) {
    paintBox(painter, context, bounds, part, polygon, Place::Among);
}

void Surfaces::drawFloatingBox(Painter& painter, Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& part) {
    paintBox(painter, context, bounds, part, part.box.polygon, Place::Floating);
}

void Surfaces::paintBox(Painter& painter, Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& part, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon, Place place) {
    if (bounds.isEmpty() || !part.isPainted()) {
        return;
    }

    const std::array<math::Vec2, 4> radii = part.radius.resolve({bounds.width, bounds.height}, context.isRightToLeft());

    // The backdrop shows what lies behind the box through its glass, within the corners of the box, under everything the box paints.
    if (part.backdrop) {
        graphics2d::Glass2D glass = *part.backdrop;
        if (!part.backdropBlurImage.empty() && glass.blurMap) {
            glass.blurMap->image = context.getImage(part.backdropBlurImage, bounds.getSize());
        }

        // A glass whose picture of the map still loads shows what lies behind it without the blur of the map.
        if (glass.blurMap && glass.blurMap->kind == graphics2d::BlurMap2D::Kind::Map && !glass.blurMap->image.isValid()) {
            glass.blurMap.reset();
        }

        painter.drawGlass({.bounds = bounds, .polygon = polygon, .radii = getShapeRadii(bounds, radii)}, glass);
        if (!part.isBoxPainted()) {
            return;
        }
    }

    if (part.image != nullptr) {
        drawNineSlice(painter, context, *part.image, bounds, part.box.background.color);
        if (part.imageCover.a > 0.0F) {
            painter.drawShape({.bounds = bounds, .polygon = polygon, .radii = getShapeRadii(bounds, radii), .color = part.imageCover});
        }

        return;
    }

    if (isShape(part.box, radii, polygon != nullptr)) {
        const graphics2d::Box2D::Side& side = part.box.border.sides.front();
        const bool bordered = side.width > 0.0F && side.color.a > 0.0F;
        painter.drawShape({.bounds = bounds, .polygon = polygon, .radii = getShapeRadii(bounds, radii), .color = part.box.background.color, .borderWidth = bordered ? side.width : 0.0F, .borderColor = bordered ? side.color : math::Color::transparent()});
        return;
    }

    if (place == Place::Floating) {
        painter.drawFloatingBox(bounds, part.box, radii, polygon);
    } else {
        painter.drawBox(bounds, part.box, radii, polygon);
    }
}

bool Surfaces::isShape(const graphics2d::Box2D& box, const std::array<math::Vec2, 4>& radii, bool polygonal) noexcept {
    const graphics2d::Box2D::Side& first = box.border.sides.front();
    for (std::size_t index = 0; index < radii.size(); ++index) {
        const graphics2d::Box2D::Side& side = box.border.sides[index];
        const bool sameSide = side.width == first.width && (side.color == first.color || side.width <= 0.0F);
        const bool rounded = polygonal || (radii[index].x == radii[index].y && box.corners[index].shape == graphics2d::Box2D::CornerShape::Round);
        if (!sameSide || !rounded) {
            return false;
        }
    }

    const bool plainBorder = !box.border.gradient && box.border.style == graphics2d::Box2D::BorderStyle::Solid && box.border.align == graphics2d::Box2D::BorderAlign::Inside;
    return plainBorder && !box.background.gradient && box.shadows.empty() && box.outline.width <= 0.0F;
}

std::array<float, 4> Surfaces::getShapeRadii(const math::Rect2D& bounds, const std::array<math::Vec2, 4>& radii) noexcept {
    const float half = std::min(bounds.width, bounds.height) * 0.5F;
    return {std::min(radii[0].x, half), std::min(radii[1].x, half), std::min(radii[2].x, half), std::min(radii[3].x, half)};
}

// A shape rounds each corner by at most half its shorter side, so the radius needs no limit here.
void Surfaces::fill(Painter& painter, const math::Rect2D& bounds, math::Color color, float radius) {
    fill(painter, bounds, color, getRadii(radius));
}

void Surfaces::fill(Painter& painter, const math::Rect2D& bounds, math::Color color, const std::array<float, 4>& radii) {
    if (color.a > 0.0F) {
        painter.drawShape({.bounds = bounds, .radii = radii, .color = color});
    }
}

void Surfaces::outline(Painter& painter, const math::Rect2D& bounds, math::Color color, float radius, float width) {
    if (color.a > 0.0F && width > 0.0F) {
        painter.drawShape({.bounds = bounds, .radii = getRadii(radius), .color = math::Color::transparent(), .borderWidth = width, .borderColor = color});
    }
}

void Surfaces::drawGlass(Painter& painter, Context& context, const math::Rect2D& bounds, std::optional<math::Color> border, float radius) {
    const math::Color tint = context.getColor(Theme::Color::Glass);
    const float width = context.getMetric(Theme::Metric::BorderWidth);
    const bool bordered = border && border->a > 0.0F && width > 0.0F;
    const float rounding = std::min(radius, std::min(bounds.width, bounds.height) * 0.5F);
    graphics2d::Shape2D shape{.bounds = bounds, .radii = {rounding, rounding, rounding, rounding}, .color = tint, .borderWidth = bordered ? width : 0.0F, .borderColor = bordered ? *border : math::Color::transparent()};
    if (tint.a >= 1.0F) {
        painter.drawShape(shape);
        return;
    }

    // The glass blurs, bends and lights in UI units, which the transforms of the nodes around it scale like the shape.
    const graphics2d::Glass2D glass{
        .blur = context.getMetric(Theme::Metric::GlassBlur),
        .saturation = context.getMetric(Theme::Metric::GlassSaturation),
        .tint = tint,
        .rim = std::clamp(context.getMetric(Theme::Metric::GlassRim), 0.0F, 1.0F),
        .rimWidth = width,
        .refraction = context.getMetric(Theme::Metric::GlassRefraction),
    };
    shape.color = math::Color::white();
    painter.drawGlass(shape, glass);
}

std::array<float, 4> Surfaces::getRadii(float radius) noexcept {
    return {radius, radius, radius, radius};
}

float Surfaces::getInnerRadius(float radius, float inset) noexcept {
    return std::max(0.0F, radius - inset);
}

void Surfaces::drawShadow(Painter& painter, Context& context, const math::Rect2D& bounds, float radius, float lift) {
    drawShadow(painter, context, bounds, getRadii(radius), lift);
}

// The shadow is the surface moved down by the offset and blurred by the size of the shadow, so it starts at half its color along the edge of the surface that casts it.
void Surfaces::drawShadow(Painter& painter, Context& context, const math::Rect2D& bounds, const std::array<float, 4>& radii, float lift) {
    const float size = context.getMetric(Theme::Metric::ShadowSize) * lift;
    const math::Color shade = context.getColor(Theme::Color::Shadow);
    const math::Color color = shade.withAlpha(shade.a * lift);
    if (size <= 0.0F || color.a <= 0.0F) {
        return;
    }

    const std::array<Painter::Shadow, 1> shadows{{{.offset = {0.0F, context.getMetric(Theme::Metric::ShadowOffset) * lift}, .size = size, .color = color}}};
    painter.drawShadows(bounds, radii, shadows);
}

math::Insets Surfaces::getPadding(Context& context, Theme::Surface role) {
    const Theme::Image* image = context.getSurface(role);
    return image != nullptr ? image->padding : math::Insets{};
}

math::Insets Surfaces::getFrame(Context& context, Theme::Surface role) {
    const Theme::Image* image = context.getSurface(role);
    return image != nullptr ? image->padding : math::Insets::uniform(context.getMetric(Theme::Metric::BorderWidth));
}

} // namespace haylen::ui
