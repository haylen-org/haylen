#include "3d/graphics/CellShelves3D.hpp"

#include <algorithm>
#include <cstddef>

namespace haylen::graphics3d {

std::optional<math::Vec2> CellShelves3D::take(int width, int height) {
    if (width > side || height > side) {
        return std::nullopt;
    }

    // The lowest row that holds the cell wastes the least room above it.
    Shelf* best = nullptr;
    for (Shelf& shelf : shelves) {
        const bool fits = shelf.height >= height && std::ranges::any_of(shelf.spans, [width](const Span& span) { return !span.used && span.width >= width; });
        if (fits && (best == nullptr || shelf.height < best->height)) {
            best = &shelf;
        }
    }

    const int bottom = shelves.empty() ? 0 : shelves.back().y + shelves.back().height;
    const bool wastes = best != nullptr && best->height > height * 2;
    if ((best == nullptr || wastes) && bottom + height <= side) {
        shelves.push_back({.y = bottom, .height = height, .spans = {{.x = 0, .width = side}}});
        best = &shelves.back();
    }

    if (best == nullptr) {
        return std::nullopt;
    }

    const std::optional<int> x = takeSpan(*best, width);
    return math::Vec2{static_cast<float>(*x), static_cast<float>(best->y)};
}

std::optional<int> CellShelves3D::takeSpan(Shelf& shelf, int width) {
    const auto span = std::ranges::find_if(shelf.spans, [width](const Span& candidate) { return !candidate.used && candidate.width >= width; });
    if (span == shelf.spans.end()) {
        return std::nullopt;
    }

    const int x = span->x;
    const Span rest{.x = x + width, .width = span->width - width};
    *span = {.x = x, .width = width, .used = true};
    if (rest.width > 0) {
        shelf.spans.insert(span + 1, rest);
    }

    return x;
}

// A free part joins the free parts beside it, and the last rows leave once nothing uses them, so later cells of another height take their room.
void CellShelves3D::give(const math::Rect2D& area) {
    const auto shelf = std::ranges::find(shelves, static_cast<int>(area.y), &Shelf::y);
    if (shelf == shelves.end()) {
        return;
    }

    std::vector<Span>& spans = shelf->spans;
    const auto found = std::ranges::find(spans, static_cast<int>(area.x), &Span::x);
    if (found == spans.end()) {
        return;
    }

    found->used = false;
    for (std::size_t index = 1; index < spans.size();) {
        if (spans[index - 1].used || spans[index].used) {
            ++index;
            continue;
        }

        spans[index - 1].width += spans[index].width;
        spans.erase(spans.begin() + static_cast<std::ptrdiff_t>(index));
    }

    while (!shelves.empty() && shelves.back().spans.size() == 1 && !shelves.back().spans.front().used) {
        shelves.pop_back();
    }
}

} // namespace haylen::graphics3d
