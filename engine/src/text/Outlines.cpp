#include "haylen/text/Outlines.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/math/Polygon2D.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/Layout.hpp"

namespace haylen::text {

std::vector<std::vector<math::Vec2>> Outlines::make(const Layout& layout, float tolerance) {
    if (!(std::isfinite(tolerance) && tolerance >= 0.0F)) {
        throw std::invalid_argument("The tolerance of the outlines of a text must be a finite number of 0 or more.");
    }

    float smallest = kJoiningSize;
    for (const Layout::Look& look : layout.looks) {
        if (!look.font->isDistanceField()) {
            throw std::invalid_argument("A bitmap font has no outlines. Use a TrueType or an OpenType font.");
        }

        smallest = look.size > 0.0F ? std::min(smallest, look.size) : smallest;
    }

    const float zoom = kJoiningSize / smallest;
    std::vector<std::vector<math::Vec2>> pieces;
    for (const Layout::Glyph& glyph : layout.glyphs) {
        const Layout::Look& look = layout.looks[glyph.look];
        if (!glyph.visible || glyph.image.isValid()) {
            continue;
        }

        const float factor = look.size / look.font->getNativeSize();
        const float stray = tolerance > 0.0F ? tolerance : look.size * kToleranceShare;
        const float pen = glyph.position.x - look.font->getGlyph(glyph.index).offset.x * factor;
        for (std::vector<math::Vec2>& outline : look.font->getOutlines(glyph.index, stray / factor)) {
            for (math::Vec2& point : outline) {
                const float height = point.y * factor;
                point = math::Vec2{pen + point.x * factor - look.skew * height, glyph.baseline + height} * zoom;
            }

            if (look.weight > 0.0F) {
                appendSwept(outline, look.weight * zoom, pieces);
            } else {
                pieces.push_back(std::move(outline));
            }
        }
    }

    for (const Layout::Box& box : layout.boxes) {
        const bool inked = box.kind == Layout::Box::Kind::Underline || box.kind == Layout::Box::Kind::Strike || box.kind == Layout::Box::Kind::Rule;
        if (box.visible && inked) {
            const math::Vec2 start = math::Vec2{box.rect.x, box.rect.y} * zoom;
            const math::Vec2 end = math::Vec2{box.rect.x + box.rect.width, box.rect.y + box.rect.height} * zoom;
            pieces.push_back({start, {end.x, start.y}, end, {start.x, end.y}});
        }
    }

    std::vector<std::vector<math::Vec2>> outlines = math::Polygon2D::unite(pieces);
    for (std::vector<math::Vec2>& outline : outlines) {
        for (math::Vec2& point : outline) {
            point = point / zoom;
        }
    }

    return outlines;
}

void Outlines::appendSwept(const std::vector<math::Vec2>& outline, float weight, std::vector<std::vector<math::Vec2>>& swept) {
    for (const float side : {-weight, weight}) {
        std::vector<math::Vec2>& moved = swept.emplace_back(outline);
        for (math::Vec2& point : moved) {
            point.x += side;
        }
    }

    // Every box winds as the outer outlines do, whichever way its line goes, so no box cuts a hole.
    for (std::size_t index = 0; index < outline.size(); ++index) {
        const math::Vec2 from = outline[index];
        const math::Vec2 to = outline[(index + 1) % outline.size()];
        if (from.y != to.y) {
            const math::Vec2& top = from.y < to.y ? from : to;
            const math::Vec2& bottom = from.y < to.y ? to : from;
            swept.push_back({{top.x - weight, top.y}, {top.x + weight, top.y}, {bottom.x + weight, bottom.y}, {bottom.x - weight, bottom.y}});
        }
    }
}

} // namespace haylen::text
