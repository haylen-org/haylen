#include "haylen/ui/paint/Painter.hpp"

#include <stdexcept>
#include <utility>

namespace haylen::ui {

void Painter::pushOpacity(float value) {
    if (opacityDepth == opacities.size()) {
        throw std::length_error("A painter nests opacities at most eight levels deep.");
    }

    opacities[opacityDepth] = opacity;
    ++opacityDepth;
    opacity *= value;
}

void Painter::popOpacity() {
    if (opacityDepth == 0) {
        throw std::logic_error("The \"popOpacity\" call has no matching \"pushOpacity\".");
    }

    --opacityDepth;
    opacity = opacities[opacityDepth];
}

void Painter::drawShape(const graphics2d::Shape& shape) {
    recordShape(shape, graphics::BlendMode::Type::Alpha);
}

void Painter::eraseShape(const graphics2d::Shape& shape) {
    recordShape(shape, graphics::BlendMode::Type::Erase);
}

void Painter::recordShape(const graphics2d::Shape& shape, graphics::BlendMode::Type blend) {
    DrawList::Shape& recorded = list.add<DrawList::Shape>();
    recorded.shape = shape;
    recorded.shape.color = applyOpacity(shape.color);
    recorded.shape.borderColor = applyOpacity(shape.borderColor);
    recorded.blend = blend;
}

void Painter::drawPolygon(std::span<const math::Vec2> points, math::Color color) {
    DrawList::Polygon& recorded = list.add<DrawList::Polygon>();
    recorded.points.assign(points.begin(), points.end());
    recorded.color = applyOpacity(color);
}

void Painter::drawPolyline(std::span<const math::Vec2> points, const Line& line) {
    if (points.size() < 2 || line.width <= 0.0F || line.color.a <= 0.0F) {
        return;
    }

    DrawList::Polyline& recorded = list.add<DrawList::Polyline>();
    recorded.points.assign(points.begin(), points.end());
    recorded.width = line.width;
    recorded.color = applyOpacity(line.color);
    recorded.join = line.join;
    recorded.cap = line.cap;
    recorded.closed = line.closed;
}

void Painter::drawGlass(const graphics2d::Shape& shape, const graphics2d::Glass& glass) {
    DrawList::Glass& recorded = list.add<DrawList::Glass>();
    recorded.shape = shape;
    recorded.shape.color = applyOpacity(shape.color);
    recorded.shape.borderColor = applyOpacity(shape.borderColor);
    recorded.glass = glass;
}

// The box keeps the storage of the shadows the command held, so a box that records again with as many shadows allocates nothing.
void Painter::drawBox(const math::Rect2D& rect, const graphics2d::Box2D& box) {
    DrawList::Box& recorded = list.add<DrawList::Box>();
    recorded.rect = rect;
    recorded.box = box;
    if (opacity >= 1.0F) {
        return;
    }

    recorded.box.background.color = applyOpacity(box.background.color);
    for (graphics2d::Box2D::Side& side : recorded.box.border.sides) {
        side.color = applyOpacity(side.color);
    }

    for (graphics2d::Box2D::Shadow& shadow : recorded.box.shadows) {
        shadow.color = applyOpacity(shadow.color);
    }

    recorded.box.outline.color = applyOpacity(box.outline.color);
}

// Each shadow is the box moved by its offset, with an edge that fades over twice its size centered on the edge of the box, as a blur does, so it starts at half its color along that edge and clears the size away from it.
void Painter::drawShadows(const math::Rect2D& bounds, float radius, std::span<const Shadow> shadows) {
    for (const Shadow& shadow : shadows) {
        if (shadow.size <= 0.0F || shadow.color.a <= 0.0F) {
            continue;
        }

        const math::Rect2D cast = bounds.translated(shadow.offset);
        pushClip(cast.expanded(shadow.size), 0.0F, ClipMode::Replace);
        drawShape({.bounds = cast, .radii = {radius, radius, radius, radius}, .color = shadow.color, .softness = shadow.size * 2.0F});
        popClip();
    }
}

void Painter::drawOutline(const math::Rect2D& bounds, float radius, float width, math::Color color) {
    if (color.a > 0.0F && width > 0.0F) {
        drawShape({.bounds = bounds, .radii = {radius, radius, radius, radius}, .color = math::Color::transparent(), .borderWidth = width, .borderColor = color});
    }
}

void Painter::drawText(std::shared_ptr<const text::Layout> layout, std::shared_ptr<text::FontFamily> family, std::string_view content, math::Vec2 position, const text::Style& style, std::span<const text::ColorRun> colors) {
    DrawList::Text& recorded = list.add<DrawList::Text>();
    recorded.layout = std::move(layout);
    recorded.family = std::move(family);
    recorded.content.assign(content);
    recorded.position = position;
    recorded.style = style;
    recorded.style.color = applyOpacity(style.color);
    recorded.style.outlineColor = applyOpacity(style.outlineColor);
    recorded.colors.assign(colors.begin(), colors.end());
    for (text::ColorRun& run : recorded.colors) {
        run.color = applyOpacity(run.color);
    }
}

void Painter::drawRichText(std::shared_ptr<text::RichText> richText, math::Vec2 position, math::Color tint) {
    DrawList::RichText& recorded = list.add<DrawList::RichText>();
    recorded.richText = std::move(richText);
    recorded.position = position;
    recorded.scale = {1.0F, 1.0F};
    recorded.tint = applyOpacity(tint);
}

// A picture with rounded corners that shows its whole texture draws as a shape that the texture fills, whose edge fades over one pixel, and one that shows a part of its texture draws inside a clip of the rounded shape.
void Painter::drawImage(const graphics::Texture& texture, const math::Rect2D& area, math::Color tint, math::Rect2D source, float radius) {
    if (!texture.isValid() || area.width <= 0.0F || area.height <= 0.0F) {
        return;
    }

    const math::Rect2D whole{0.0F, 0.0F, texture.getSize().x, texture.getSize().y};
    const math::Rect2D shown = source.isEmpty() ? whole : source;
    if (shown.width <= 0.0F || shown.height <= 0.0F) {
        return;
    }

    if (radius > 0.0F && shown == whole) {
        drawShape({.bounds = area, .radii = {radius, radius, radius, radius}, .color = tint, .texture = texture});
        return;
    }

    if (radius > 0.0F) {
        pushClip(area, radius);
    }

    DrawList::Image& recorded = list.add<DrawList::Image>();
    recorded.texture = texture;
    recorded.area = area;
    recorded.source = shown;
    recorded.tint = applyOpacity(tint);
    if (radius > 0.0F) {
        popClip();
    }
}

void Painter::drawNineSlice(const graphics2d::NineSlice& slice, const math::Rect2D& area, math::Color color, float borderScale) {
    if (!slice.isValid() || area.isEmpty()) {
        return;
    }

    DrawList::NineSlice& recorded = list.add<DrawList::NineSlice>();
    recorded.slice = slice;
    recorded.area = area;
    recorded.color = applyOpacity(color);
    recorded.borderScale = borderScale;
}

void Painter::pushClip(const math::Rect2D& rect, float radius, ClipMode mode) {
    requireNoFilter();
    const bool replace = mode == ClipMode::Replace;
    if (replace && (openClips > 0 || openFades > 0)) {
        throw std::logic_error("A clip that replaces the clips around it opens only while no clip or fade of the list is open.");
    }

    DrawList::PushClip& recorded = list.add<DrawList::PushClip>();
    recorded.rect = rect;
    recorded.radius = radius;
    recorded.replace = replace;
    ++openClips;
}

void Painter::popClip() {
    requireNoFilter();
    if (openClips == 0) {
        throw std::logic_error("The \"popClip\" call has no matching \"pushClip\".");
    }

    static_cast<void>(list.add<DrawList::PopClip>());
    --openClips;
}

void Painter::pushFade(const math::Rect2D& rect, const graphics2d::Renderer2D::Fade& edges) {
    requireNoFilter();
    DrawList::PushFade& recorded = list.add<DrawList::PushFade>();
    recorded.rect = rect;
    recorded.fade = edges;
    ++openFades;
}

void Painter::popFade() {
    requireNoFilter();
    if (openFades == 0) {
        throw std::logic_error("The \"popFade\" call has no matching \"pushFade\".");
    }

    static_cast<void>(list.add<DrawList::PopFade>());
    --openFades;
}

void Painter::pushFilter(const graphics2d::Filter2D::ColorMatrix& colors) {
    list.add<DrawList::PushFilter>().colors = colors;
    ++openFilters;
}

void Painter::popFilter() {
    if (openFilters == 0) {
        throw std::logic_error("The \"popFilter\" call has no matching \"pushFilter\".");
    }

    static_cast<void>(list.add<DrawList::PopFilter>());
    --openFilters;
}

void Painter::requireNoFilter() const {
    if (openFilters > 0) {
        throw std::logic_error("The draws inside a filter take no clip or fade. Close the filter first.");
    }
}

void Painter::drawChildren() {
    if (openClips > 0 || openFades > 0 || openFilters > 0) {
        throw std::logic_error("Close the clips, fades and filters of a node before its children draw.");
    }

    if (childrenPlaced) {
        throw std::logic_error("The children of a node draw in one place.");
    }

    static_cast<void>(list.add<DrawList::Children>());
    childrenPlaced = true;
}

void Painter::drawLayer(PaintLayer layer) {
    list.add<DrawList::Layer>().layer = layer;
}

} // namespace haylen::ui
