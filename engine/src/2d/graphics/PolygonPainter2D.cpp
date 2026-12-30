#include "2d/graphics/PolygonPainter2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <stdexcept>

#include "2d/graphics/BlurPyramid2D.hpp"
#include "2d/graphics/BoxInstance2D.hpp"
#include "2d/graphics/RendererState2D.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics2d {

void PolygonPainter2D::checkSweep(const Shape2D& shape) {
    if (shape.sweep < math::Math::kTau) {
        throw std::invalid_argument("A shape with a polygon draws whole, so it takes no sweep below a full turn.");
    }
}

PolygonPainter2D::Place PolygonPainter2D::placeShape(const Shape2D& shape) const {
    const math::Vec2 center = shape.bounds.getCenter();
    const math::Vec2 half = shape.bounds.getSize() * 0.5F;
    return {
        .polygon = *shape.polygon,
        .size = shape.bounds.getSize(),
        .placement = math::Transform2D::translation(center) * math::Transform2D::rotation(shape.rotation) * math::Transform2D::translation(half * -1.0F),
        .pixel = state.getPixelSize(),
        .standing = center.y + std::fabs(std::sin(shape.rotation)) * half.x + std::fabs(std::cos(shape.rotation)) * half.y,
        .part = RendererState2D::getTexturePart(shape),
    };
}

bool PolygonPainter2D::isOpaque(const math::Color& color, const graphics::Gradient* gradient) noexcept {
    if (gradient == nullptr) {
        return color.a >= 1.0F;
    }

    return std::ranges::all_of(gradient->getStops(), [](const graphics::Gradient::Stop& stop) { return stop.color.a >= 1.0F; });
}

PolygonTessellation2D::Bands PolygonPainter2D::getFill(float distance, float half, math::Color color, EdgeColor2D edges) noexcept {
    PolygonTessellation2D::Bands bands;
    bands.add(distance + half, edges.fade(color, 0.0F));
    bands.add(distance - half, color);
    return bands;
}

// A border thinner than the fade never reaches its color, and takes its share of it over the fill.
PolygonTessellation2D::Bands PolygonPainter2D::getBody(float distance, float width, float half, math::Color fill, math::Color border, EdgeColor2D edges) noexcept {
    if (!(width > 0.0F)) {
        return getFill(distance, half, fill, edges);
    }

    const float share = std::min(width / (2.0F * half), 1.0F);
    const math::Color line = edges.cover(fill, border, share);
    const math::Color clear = edges.fade(line, 0.0F);
    const float middle = width * 0.5F;
    PolygonTessellation2D::Bands bands{.filled = fill.a > 0.0F};
    bands.add(distance + half, clear);
    bands.add(distance - std::min(half, middle), line);
    bands.add(distance - std::max(width - half, middle), line);
    bands.add(distance - width - half, bands.filled ? fill : clear);
    return bands;
}

void PolygonPainter2D::paintFill(const Place& place, float distance, float half, math::Color color, const graphics::Texture& texture, const DrawOrder2D& order) {
    paint(place, getFill(distance, half, color, EdgeColor2D(order.blend)), texture, order);
}

void PolygonPainter2D::paintBody(const Place& place, float distance, float width, float half, math::Color fill, math::Color border, const DrawOrder2D& order) {
    paint(place, getBody(distance, width, half, fill, border, EdgeColor2D(order.blend)), state.white, order);
}

void PolygonPainter2D::paint(const Place& place, const PolygonTessellation2D::Bands& bands, const graphics::Texture& texture, const DrawOrder2D& order) {
    const PathTessellation2D::Triangles& triangles = place.polygon.getTessellation().getBands(place.polygon, place.size, place.pixel, bands);
    state.addPlacedMesh(texture, triangles.vertices, triangles.indices, place.placement, order, place.standing, place.part);
}

// The fill and the border of a shape without a texture are one mesh. The fill of one with a texture draws apart, and reaches under an opaque border as far as its middle, so nothing shows between them.
void PolygonPainter2D::drawShape(const Shape2D& shape, const DrawOrder2D& order) {
    checkSweep(shape);
    const Place place = placeShape(shape);
    const float half = std::max(place.pixel, shape.softness) * 0.5F;
    const float width = std::min(shape.borderWidth, std::min(place.size.x, place.size.y) * 0.5F);
    if (!shape.texture.isValid()) {
        paintBody(place, 0.0F, width, half, shape.color, shape.borderColor, order);
        return;
    }

    const float inset = shape.borderColor.a >= 1.0F ? width * 0.5F : width;
    paintFill(place, -inset, half, shape.color, shape.texture, order);
    if (width > 0.0F && shape.borderColor.a > 0.0F) {
        paintBody(place, 0.0F, width, half, math::Color::transparent(), shape.borderColor, order);
    }
}

// The parts of a box draw from the lowest: its outer shadows from the last one up, its background with its border, its inner shadows from the last one up and its outline.
void PolygonPainter2D::drawBox(const math::Rect2D& rect, const Box2D& box, const DrawOrder2D& order) {
    const Box2D::Side& side = box.border.sides[0];
    const float share = box.border.align == Box2D::BorderAlign::Inside ? 0.0F : (box.border.align == Box2D::BorderAlign::Center ? 0.5F : 1.0F);
    const Line border{
        .outer = side.width * share,
        .width = side.width,
        .color = side.color,
        .gradient = box.border.gradient ? &*box.border.gradient : nullptr,
        .style = box.border.style,
        .dash = box.border.dash,
        .gap = box.border.gap,
    };
    const Place place{
        .polygon = *box.polygon,
        .size = rect.getSize(),
        .placement = math::Transform2D::translation(rect.getMin()),
        .pixel = state.getPixelSize(),
        .standing = rect.getBottom() + border.outer,
    };

    const graphics::Gradient* background = box.background.gradient ? &*box.background.gradient : nullptr;
    const bool lined = border.width <= 0.0F || border.style != Box2D::BorderStyle::Solid || isOpaque(border.color, border.gradient);
    const bool covered = state.tint.a >= 1.0F && lined && isOpaque(box.background.color, background);
    for (auto shadow = box.shadows.rbegin(); shadow != box.shadows.rend(); ++shadow) {
        if (!shadow->inset && shadow->color.a > 0.0F) {
            drawOuterShadow(place, *shadow, border.outer, covered, order);
        }
    }

    drawBody(place, rect, box, border, order);

    for (auto shadow = box.shadows.rbegin(); shadow != box.shadows.rend(); ++shadow) {
        if (shadow->inset && shadow->color.a > 0.0F) {
            drawInnerShadow(place, rect.expanded(border.outer), *shadow, border.outer - border.width, order);
        }
    }

    const Box2D::Outline& outline = box.outline;
    drawLine(place, rect, {.outer = border.outer + outline.offset + outline.width, .width = outline.width, .color = outline.color, .style = outline.style, .dash = outline.dash, .gap = outline.gap}, order);
}

// A solid border without a gradient is one mesh with its background. The background shows through the gaps of dashes, and reaches under any other opaque border as far as its middle, so nothing shows between them.
void PolygonPainter2D::drawBody(const Place& place, const math::Rect2D& rect, const Box2D& box, const Line& border, const DrawOrder2D& order) {
    const float half = place.pixel * 0.5F;
    const math::Color color = box.background.color;
    const bool solid = border.style == Box2D::BorderStyle::Solid;
    if (!box.background.gradient && border.gradient == nullptr && solid) {
        if (color.a > 0.0F || border.isVisible()) {
            paintBody(place, border.outer, border.width, half, color, border.color, order);
        }

        return;
    }

    float edge = border.outer;
    if (solid) {
        edge -= isOpaque(border.color, border.gradient) ? border.width * 0.5F : border.width;
    }

    if (box.background.gradient) {
        openMask(place, Renderer2D::MaskMode::Inside, order);
        paintFill(place, edge, half, math::Color::white(), state.white, getInnerOrder(order));
        endMaskShape();
        fillGradient(place, rect, *box.background.gradient, border.outer, getInnerOrder(order));
        renderer.popMask();
    } else if (color.a > 0.0F) {
        paintFill(place, edge, half, color, state.white, order);
    }

    drawLine(place, rect, border, order);
}

void PolygonPainter2D::drawLine(const Place& place, const math::Rect2D& area, const Line& line, const DrawOrder2D& order) {
    if (!line.isVisible()) {
        return;
    }

    if (line.gradient == nullptr) {
        strokeLine(place, line, line.color, order);
        return;
    }

    openMask(place, Renderer2D::MaskMode::Inside, order);
    strokeLine(place, line, math::Color::white(), getInnerOrder(order));
    endMaskShape();
    fillGradient(place, area, *line.gradient, line.outer, getInnerOrder(order));
    renderer.popMask();
}

// The dashes run along the middle of the line, a whole number of them around the polygon with gaps that take up what is left, and half a gap at the start and the end of the outline. A dot is a dash without a length between two round caps.
void PolygonPainter2D::strokeLine(const Place& place, const Line& line, math::Color color, const DrawOrder2D& order) {
    if (line.style == Box2D::BorderStyle::Solid) {
        paintBody(place, line.outer, line.width, place.pixel * 0.5F, math::Color::transparent(), color, order);
        return;
    }

    const std::span<const math::Vec2> outline = place.polygon.getTessellation().getOutline(place.polygon, place.size, place.pixel, line.outer - line.width * 0.5F);
    if (outline.size() < 3) {
        return;
    }

    float length = math::Vec2::distance(outline.back(), outline.front());
    for (std::size_t point = 1; point < outline.size(); ++point) {
        length += math::Vec2::distance(outline[point - 1], outline[point]);
    }

    const bool dotted = line.style == Box2D::BorderStyle::Dotted;
    const float defaultDash = line.dash > 0.0F ? line.dash : 3.0F * line.width;
    const float defaultGap = 2.0F * line.width;
    const float dash = dotted ? 0.0F : defaultDash;
    const float gap = line.gap > 0.0F ? line.gap + (dotted ? line.width : 0.0F) : defaultGap;
    const float count = std::clamp(std::round(length / (dash + gap)), 1.0F, static_cast<float>(StrokeBuilder2D::kMaxDashes / 2));
    const float step = length / count;
    const float drawn = std::min(dash, step);
    const std::array<float, 2> pattern{drawn, step - drawn};
    const Stroke2D stroke{.width = line.width, .color = color, .cap = dotted ? Stroke2D::Cap::Round : Stroke2D::Cap::Butt, .closed = true, .dashes = pattern, .dashOffset = drawn + pattern[1] * 0.5F};
    state.strokes.build(outline, stroke, place.pixel, state.white.getSize(), EdgeColor2D(order.blend));
    state.addPlacedMesh(state.white, state.strokes.getVertices(), state.strokes.getIndices(), place.placement, order, place.standing);
}

void PolygonPainter2D::fillGradient(const Place& place, const math::Rect2D& area, const graphics::Gradient& gradient, float reach, const DrawOrder2D& order) {
    BoxInstance2D::Part part;
    part.frame = area.expanded(std::max(reach, 0.0F) + 2.0F * place.pixel);
    part.area = area;
    part.fillGradient = &gradient;
    state.addBoxPart(part, place.pixel, order, place.standing);
}

// The shadow falls only outside the polygon, which a mask leaves out unless the box covers it, and a shadow without a blur keeps the edge of one pixel that every edge has.
void PolygonPainter2D::drawOuterShadow(const Place& place, const Box2D::Shadow& shadow, float edge, bool covered, const DrawOrder2D& order) {
    const float half = place.pixel * 0.5F;
    const DrawOrder2D inner = getInnerOrder(order);
    if (!covered) {
        openMask(place, Renderer2D::MaskMode::Outside, order);
        paintFill(place, edge, half, math::Color::white(), state.white, inner);
        endMaskShape();
    }

    Place cast = place;
    cast.placement = math::Transform2D::translation(shadow.offset) * place.placement;
    if (shadow.blur > 0.0F) {
        renderer.beginGroup({.order = covered ? placeGroup(place, order) : inner, .filter = {.blur = shadow.blur * 0.5F / BlurPyramid2D::kDeviation}});
        paintFill(cast, edge + shadow.spread, half, shadow.color, state.white, inner);
        renderer.endGroup();
    } else {
        paintFill(cast, edge + shadow.spread, half, shadow.color, state.white, covered ? order : inner);
    }

    if (!covered) {
        renderer.popMask();
    }
}

// The shadow covers the inside of the border, and the polygon that lets the light in, moved by the offset and in by the spread, takes it away again where it blurs or not.
void PolygonPainter2D::drawInnerShadow(const Place& place, const math::Rect2D& cover, const Box2D::Shadow& shadow, float edge, const DrawOrder2D& order) {
    const float half = place.pixel * 0.5F;
    const DrawOrder2D inner = getInnerOrder(order);
    openMask(place, Renderer2D::MaskMode::Inside, order);
    paintFill(place, edge, half, math::Color::white(), state.white, inner);
    endMaskShape();
    renderer.drawRect(cover.expanded(2.0F * place.pixel), shadow.color, inner);

    // The light draws on a layer of its own, so it takes the shadow away after it covered, whatever the canvas sorts by.
    DrawOrder2D erased = inner;
    erased.layer = 1;
    erased.blend = graphics::BlendMode::Type::Erase;
    Place cast = place;
    cast.placement = math::Transform2D::translation(shadow.offset) * place.placement;
    tint = state.tint;
    state.tint = math::Color::white();
    if (shadow.blur > 0.0F) {
        renderer.beginGroup({.order = erased, .filter = {.blur = shadow.blur * 0.5F / BlurPyramid2D::kDeviation}});
        paintFill(cast, edge - shadow.spread, half, math::Color::white(), state.white, inner);
        renderer.endGroup();
    } else {
        paintFill(cast, edge - shadow.spread, half, math::Color::white(), state.white, erased);
    }

    state.tint = tint;
    renderer.popMask();
}

void PolygonPainter2D::drawGlass(const Shape2D& shape, const Glass2D& glass, const DrawOrder2D& order) {
    checkSweep(shape);
    if (order.material.isValid()) {
        throw std::invalid_argument("A glass with a polygon draws with the program of the renderer and takes no material. Draw a glass without the polygon instead.");
    }

    const Place place = placeShape(shape);
    const float margin = place.pixel + shape.softness * 0.5F;
    const float depth = std::max({glass.refraction * kRefractionBand, glass.rimWidth, shape.borderWidth + margin});
    state.addPolygonGlass(shape, glass, place.polygon.getTessellation().getGlass(place.polygon, place.size, place.pixel, margin, depth), place.placement, order);
}

void PolygonPainter2D::openMask(const Place& place, Renderer2D::MaskMode mode, const DrawOrder2D& order) {
    tint = state.tint;
    renderer.pushMask({.mode = mode, .order = placeGroup(place, order)});
    state.tint = math::Color::white();
}

void PolygonPainter2D::endMaskShape() {
    renderer.endMaskShape();
    state.tint = tint;
}

DrawOrder2D PolygonPainter2D::placeGroup(const Place& place, const DrawOrder2D& order) const {
    DrawOrder2D placed = order;
    const Canvas2D& canvas = state.getCanvas();
    if (canvas.options.sort == Renderer2D::SortMode::Y && !state.listStanding) {
        placed.sortOffset += state.transform.apply({0.0F, place.standing}).y - canvas.getWorldBounds().getBottom();
    }

    return placed;
}

DrawOrder2D PolygonPainter2D::getInnerOrder(const DrawOrder2D& order) noexcept {
    return {.visibility = order.visibility};
}

} // namespace haylen::graphics2d
