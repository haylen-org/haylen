#include "runtime/linux/WaylandInputRegion.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace haylen::platform::linux {

std::vector<WaylandInputRegion::Rectangle> WaylandInputRegion::fill(std::span<const math::Polygon2D::Outline> outlines, float scale) {
    float top = std::numeric_limits<float>::max();
    float bottom = std::numeric_limits<float>::lowest();
    for (const math::Polygon2D::Outline& outline : outlines) {
        for (const math::Vec2 point : outline) {
            top = std::min(top, point.y / scale);
            bottom = std::max(bottom, point.y / scale);
        }
    }

    std::vector<Rectangle> rectangles;
    if (top > bottom) {
        return rectangles;
    }

    // Each row samples the outlines at its middle, and a span that the row before held too grows the rectangle of that span by the row.
    std::vector<Rectangle> open;
    const auto firstRow = static_cast<int>(std::floor(top));
    const auto endRow = static_cast<int>(std::ceil(bottom));
    for (int row = firstRow; row < endRow; ++row) {
        const std::vector<Span> spans = readRow(outlines, scale, static_cast<float>(row) + 0.5F);
        std::vector<Rectangle> next;
        for (const Span& span : spans) {
            const auto continued = std::ranges::find_if(open, [&span](const Rectangle& rectangle) { return rectangle.x == span.start && rectangle.x + rectangle.width == span.end; });
            if (continued == open.end()) {
                next.push_back({.x = span.start, .y = row, .width = span.end - span.start, .height = 1});
                continue;
            }

            Rectangle grown = *continued;
            ++grown.height;
            next.push_back(grown);
            open.erase(continued);
        }

        rectangles.insert(rectangles.end(), open.begin(), open.end());
        open = std::move(next);
    }

    rectangles.insert(rectangles.end(), open.begin(), open.end());
    std::ranges::sort(rectangles, [](const Rectangle& first, const Rectangle& second) { return first.y != second.y ? first.y < second.y : first.x < second.x; });
    return rectangles;
}

// An edge crosses the row where one of its ends lies above the middle of the row and the other does not, and adds its direction to the winding from there on.
std::vector<WaylandInputRegion::Span> WaylandInputRegion::readRow(std::span<const math::Polygon2D::Outline> outlines, float scale, float y) {
    std::vector<Crossing> crossings;
    for (const math::Polygon2D::Outline& outline : outlines) {
        for (std::size_t index = 0; index < outline.size(); ++index) {
            const math::Vec2 from = outline[index] / scale;
            const math::Vec2 to = outline[(index + 1) % outline.size()] / scale;
            if ((from.y <= y) == (to.y <= y)) {
                continue;
            }

            const float x = from.x + (y - from.y) * (to.x - from.x) / (to.y - from.y);
            crossings.push_back({.x = x, .winding = to.y > from.y ? 1 : -1});
        }
    }

    std::ranges::sort(crossings, {}, &Crossing::x);

    std::vector<Span> spans;
    int winding = 0;
    float start = 0.0F;
    for (const Crossing& crossing : crossings) {
        const bool inside = winding != 0;
        winding += crossing.winding;
        if (!inside && winding != 0) {
            start = crossing.x;
            continue;
        }

        if (inside && winding == 0) {
            const Span span{.start = static_cast<int>(std::lround(start)), .end = static_cast<int>(std::lround(crossing.x))};
            if (span.end <= span.start) {
                continue;
            }

            if (!spans.empty() && spans.back().end >= span.start) {
                spans.back().end = std::max(spans.back().end, span.end);
                continue;
            }

            spans.push_back(span);
        }
    }

    return spans;
}

} // namespace haylen::platform::linux
