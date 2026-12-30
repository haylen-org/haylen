#include "haylen/ui/paint/Painter.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/graphics/TextureResource.hpp"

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

void Painter::drawShape(const graphics2d::Shape2D& shape) {
    recordShape(shape, graphics::BlendMode::Type::Alpha);
}

void Painter::eraseShape(const graphics2d::Shape2D& shape) {
    recordShape(shape, graphics::BlendMode::Type::Erase);
}

// The colors of a node are straight, so a shape of premultiplied blending records them multiplied by their alpha.
void Painter::recordShape(const graphics2d::Shape2D& shape, graphics::BlendMode::Type blend) {
    const bool premultiplied = blend == graphics::BlendMode::Type::Premultiplied;
    const math::Color fill = applyOpacity(shape.color);
    const math::Color border = applyOpacity(shape.borderColor);

    graphics2d::DrawList2D::Shape& recorded = list.getDraws().add<graphics2d::DrawList2D::Shape>();
    recorded.shape = shape;
    recorded.shape.color = premultiplied ? fill.getPremultiplied() : fill;
    recorded.shape.borderColor = premultiplied ? border.getPremultiplied() : border;
    recorded.blend = blend;
}

void Painter::drawPolygon(std::span<const math::Vec2> points, math::Color color) {
    graphics2d::DrawList2D::Polygon& recorded = list.getDraws().add<graphics2d::DrawList2D::Polygon>();
    recorded.points.assign(points.begin(), points.end());
    recorded.color = applyOpacity(color);
}

void Painter::drawPolyline(std::span<const math::Vec2> points, const Line& line) {
    if (points.size() < 2 || line.width <= 0.0F || line.color.a <= 0.0F) {
        return;
    }

    graphics2d::DrawList2D::Polyline& recorded = list.getDraws().add<graphics2d::DrawList2D::Polyline>();
    recorded.points.assign(points.begin(), points.end());
    recorded.width = line.width;
    recorded.color = applyOpacity(line.color);
    recorded.join = line.join;
    recorded.cap = line.cap;
    recorded.closed = line.closed;
}

void Painter::drawGlass(const graphics2d::Shape2D& shape, const graphics2d::Glass2D& glass) {
    graphics2d::DrawList2D::Glass& recorded = list.getDraws().add<graphics2d::DrawList2D::Glass>();
    recorded.shape = shape;
    recorded.shape.color = applyOpacity(shape.color);
    recorded.shape.borderColor = applyOpacity(shape.borderColor);
    recorded.glass = glass;
}

void Painter::drawBox(const math::Rect2D& rect, const graphics2d::Box2D& box) {
    static_cast<void>(recordBox(rect, box));
}

void Painter::drawBox(const math::Rect2D& rect, const graphics2d::Box2D& box, const std::array<math::Vec2, 4>& radii, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon) {
    graphics2d::Box2D& recorded = recordBox(rect, box);
    recorded.polygon = polygon;
    for (std::size_t index = 0; index < radii.size(); ++index) {
        recorded.corners[index].radius = radii[index];
    }
}

void Painter::drawFloatingBox(const math::Rect2D& rect, const graphics2d::Box2D& box, const std::array<math::Vec2, 4>& radii, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon) {
    const math::Rect2D reach = getReach(rect, box);
    if (reach == rect) {
        drawBox(rect, box, radii, polygon);
        return;
    }

    pushClip(reach, 0.0F, ClipMode::Replace);
    drawBox(rect, box, radii, polygon);
    popClip();
}

math::Rect2D Painter::getReach(const math::Rect2D& rect, const graphics2d::Box2D& box) noexcept {
    float border = 0.0F;
    if (box.border.align != graphics2d::Box2D::BorderAlign::Inside) {
        for (const graphics2d::Box2D::Side& side : box.border.sides) {
            border = std::max(border, side.width);
        }
    }

    const float outline = box.outline.width > 0.0F ? std::max(box.outline.offset + box.outline.width, 0.0F) : 0.0F;
    math::Rect2D reach = rect.expanded(border + outline);
    for (const graphics2d::Box2D::Shadow& shadow : box.shadows) {
        if (!shadow.inset && shadow.color.a > 0.0F) {
            reach = reach.merged(getReach(rect, shadow));
        }
    }

    return reach;
}

math::Rect2D Painter::getReach(const math::Rect2D& rect, const graphics2d::Box2D::Shadow& shadow) noexcept {
    return rect.expanded(std::max(shadow.blur * kShadowReach + shadow.spread, 0.0F)).translated(shadow.offset);
}

// The box keeps the storage of the shadows the command held, so a box that records again with as many shadows allocates nothing.
graphics2d::Box2D& Painter::recordBox(const math::Rect2D& rect, const graphics2d::Box2D& box) {
    graphics2d::DrawList2D::Box& recorded = list.getDraws().add<graphics2d::DrawList2D::Box>();
    recorded.rect = rect;
    recorded.box = box;
    if (opacity >= 1.0F) {
        return recorded.box;
    }

    recorded.box.background.color = applyOpacity(box.background.color);
    for (graphics2d::Box2D::Side& side : recorded.box.border.sides) {
        side.color = applyOpacity(side.color);
    }

    for (graphics2d::Box2D::Shadow& shadow : recorded.box.shadows) {
        shadow.color = applyOpacity(shadow.color);
    }

    recorded.box.outline.color = applyOpacity(box.outline.color);
    return recorded.box;
}

// Each shadow is the shadow of a box without a body, which draws as a ring around the box, so nothing of it shows through a surface that fades in.
void Painter::drawShadows(const math::Rect2D& bounds, float radius, std::span<const Shadow> shadows) {
    drawShadows(bounds, {radius, radius, radius, radius}, shadows);
}

void Painter::drawShadows(const math::Rect2D& bounds, const std::array<float, 4>& radii, std::span<const Shadow> shadows) {
    for (const Shadow& shadow : shadows) {
        if (shadow.size <= 0.0F || shadow.color.a <= 0.0F) {
            continue;
        }

        pushClip(getReach(bounds, graphics2d::Box2D::Shadow{.offset = shadow.offset, .blur = shadow.size}), 0.0F, ClipMode::Replace);
        recordShadow(bounds, radii, shadow);
        popClip();
    }
}

// The box takes the storage of the shadows that the command held, so a surface that records again in every frame, such as an item that follows a finger, allocates nothing.
void Painter::recordShadow(const math::Rect2D& bounds, const std::array<float, 4>& radii, const Shadow& shadow) {
    graphics2d::DrawList2D::Box& recorded = list.getDraws().add<graphics2d::DrawList2D::Box>();
    std::vector<graphics2d::Box2D::Shadow> shadows = std::move(recorded.box.shadows);
    shadows.clear();
    shadows.push_back({.offset = shadow.offset, .blur = shadow.size, .color = applyOpacity(shadow.color)});

    recorded.rect = bounds;
    recorded.box = {};
    recorded.box.shadows = std::move(shadows);
    for (std::size_t index = 0; index < radii.size(); ++index) {
        recorded.box.corners[index].radius = {radii[index], radii[index]};
    }
}

void Painter::drawOutline(const math::Rect2D& bounds, float radius, float width, math::Color color) {
    if (color.a > 0.0F && width > 0.0F) {
        drawShape({.bounds = bounds, .radii = {radius, radius, radius, radius}, .color = math::Color::transparent(), .borderWidth = width, .borderColor = color});
    }
}

void Painter::drawText(std::shared_ptr<const text::Layout> layout, std::shared_ptr<text::FontFamily> family, std::string_view content, math::Vec2 position, const text::Style& style, std::span<const text::ColorRun> colors) {
    graphics2d::DrawList2D::Text& recorded = list.getDraws().add<graphics2d::DrawList2D::Text>();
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
    graphics2d::DrawList2D::RichText& recorded = list.getDraws().add<graphics2d::DrawList2D::RichText>();
    recorded.richText = std::move(richText);
    recorded.position = position;
    recorded.scale = {1.0F, 1.0F};
    recorded.tint = applyOpacity(tint);
}

// A picture with rounded corners draws as a shape that its texture, or the part of it that shows, fills, whose edge fades over one pixel. The picture of a render target holds colors premultiplied by their alpha, so its soft edges and its glows blend as the canvases drew them.
void Painter::drawImage(const graphics::Texture& texture, const math::Rect2D& area, math::Color tint, math::Rect2D source, float radius) {
    if (!texture.isValid() || area.width <= 0.0F || area.height <= 0.0F) {
        return;
    }

    const math::Rect2D whole{0.0F, 0.0F, texture.getSize().x, texture.getSize().y};
    const math::Rect2D shown = source.isEmpty() ? whole : source;
    if (shown.width <= 0.0F || shown.height <= 0.0F) {
        return;
    }

    if (radius > 0.0F) {
        const bool premultiplied = texture.getResource()->isPremultiplied();
        recordShape({.bounds = area, .radii = {radius, radius, radius, radius}, .color = tint, .texture = texture, .source = shown}, premultiplied ? graphics::BlendMode::Type::Premultiplied : graphics::BlendMode::Type::Alpha);
        return;
    }

    graphics2d::DrawList2D::Image& recorded = list.getDraws().add<graphics2d::DrawList2D::Image>();
    recorded.texture = texture;
    recorded.area = area;
    recorded.source = shown;
    recorded.tint = applyOpacity(tint);
}

void Painter::drawNineSlice(const graphics2d::NineSlice2D& slice, const math::Rect2D& area, math::Color color, float borderScale) {
    if (!slice.isValid() || area.isEmpty()) {
        return;
    }

    graphics2d::DrawList2D::NineSlice& recorded = list.getDraws().add<graphics2d::DrawList2D::NineSlice>();
    recorded.slice = slice;
    recorded.area = area;
    recorded.color = applyOpacity(color);
    recorded.borderScale = borderScale;
}

void Painter::drawList(std::shared_ptr<const graphics2d::DrawList2D> draws, math::Vec2 origin) {
    requireNoFilter();
    list.addNested({.list = std::move(draws), .origin = origin, .tint = applyOpacity(math::Color::white())});
}

void Painter::pushClip(const math::Rect2D& rect, float radius, ClipMode mode) {
    requireNoFilter();
    const bool replace = mode == ClipMode::Replace;
    if (replace && (openClips > 0 || openFades > 0)) {
        throw std::logic_error("A clip that replaces the clips around it opens only while no clip or fade of the list is open.");
    }

    if (replace) {
        list.getDraws().add<graphics2d::DrawList2D::Mark>().value = DrawList::kReplaceClip;
        replacing = true;
    }

    graphics2d::DrawList2D::PushClip& recorded = list.getDraws().add<graphics2d::DrawList2D::PushClip>();
    recorded.rect = rect;
    recorded.radius = radius;
    ++openClips;
}

void Painter::popClip() {
    requireNoFilter();
    if (openClips == 0) {
        throw std::logic_error("The \"popClip\" call has no matching \"pushClip\".");
    }

    static_cast<void>(list.getDraws().add<graphics2d::DrawList2D::PopClip>());
    --openClips;
    if (replacing && openClips == 0) {
        list.getDraws().add<graphics2d::DrawList2D::Mark>().value = DrawList::kEndReplaceClip;
        replacing = false;
    }
}

void Painter::pushFade(const math::Rect2D& rect, const graphics2d::Renderer2D::Fade& edges) {
    requireNoFilter();
    graphics2d::DrawList2D::PushFade& recorded = list.getDraws().add<graphics2d::DrawList2D::PushFade>();
    recorded.rect = rect;
    recorded.fade = edges;
    ++openFades;
}

void Painter::popFade() {
    requireNoFilter();
    if (openFades == 0) {
        throw std::logic_error("The \"popFade\" call has no matching \"pushFade\".");
    }

    static_cast<void>(list.getDraws().add<graphics2d::DrawList2D::PopFade>());
    --openFades;
}

void Painter::pushFilter(const graphics2d::Filter2D::ColorMatrix& colors) {
    list.getDraws().add<graphics2d::DrawList2D::PushFilter>().colors = colors;
    ++openFilters;
}

void Painter::popFilter() {
    if (openFilters == 0) {
        throw std::logic_error("The \"popFilter\" call has no matching \"pushFilter\".");
    }

    static_cast<void>(list.getDraws().add<graphics2d::DrawList2D::PopFilter>());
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

    list.getDraws().add<graphics2d::DrawList2D::Mark>().value = DrawList::kChildren;
    childrenPlaced = true;
}

void Painter::drawLayer(PaintLayer layer) {
    list.getDraws().add<graphics2d::DrawList2D::Mark>().value = DrawList::getLayerMark(layer);
}

} // namespace haylen::ui
