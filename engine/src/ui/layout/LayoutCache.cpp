#include "haylen/ui/layout/LayoutCache.hpp"

#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

// Two lengths that land on the same pixel answer alike, and an exact request takes any measure whose size it already is, since a node takes exactly the size it is given.
bool LayoutCache::matches(const LayoutContext& layout, const Constraints& request, const Measure& measure) noexcept {
    if (measure.revision != layout.getRevision()) {
        return false;
    }

    using Mode = Constraints::Mode;
    const Constraints& earlier = measure.constraints;
    if (request.getWidthMode() == Mode::Exactly && request.getHeightMode() == Mode::Exactly) {
        const bool sameWidth = layout.roundX(measure.size.x) == layout.roundX(request.getAvailableWidth());
        const bool sameHeight = layout.roundY(measure.size.y) == layout.roundY(request.getAvailableHeight());
        if (sameWidth && sameHeight) {
            return true;
        }
    }

    if (request.getWidthMode() != earlier.getWidthMode() || request.getHeightMode() != earlier.getHeightMode()) {
        return false;
    }

    const bool widths = layout.roundX(request.getMinWidth()) == layout.roundX(earlier.getMinWidth()) && (!request.isWidthBounded() || layout.roundX(request.getAvailableWidth()) == layout.roundX(earlier.getAvailableWidth()));
    const bool heights = layout.roundY(request.getMinHeight()) == layout.roundY(earlier.getMinHeight()) && (!request.isHeightBounded() || layout.roundY(request.getAvailableHeight()) == layout.roundY(earlier.getAvailableHeight()));
    return widths && heights;
}

const LayoutCache::Measure* LayoutCache::find(const LayoutContext& layout, const Constraints& constraints) const noexcept {
    const std::size_t stored = count;
    for (std::size_t index = 0; index < stored; ++index) {
        if (matches(layout, constraints, measures[index])) {
            return &measures[index];
        }
    }

    return nullptr;
}

void LayoutCache::store(const LayoutContext& layout, const Constraints& constraints, math::Vec2 size, std::optional<float> baseline) noexcept {
    measures[next] = {.constraints = constraints, .size = size, .baseline = baseline, .revision = layout.getRevision()};
    next = static_cast<std::uint8_t>((static_cast<std::size_t>(next) + 1) % kMeasures);
    if (static_cast<std::size_t>(count) < kMeasures) {
        ++count;
    }
}

bool LayoutCache::isArranged(const LayoutContext& layout, const math::Rect2D& rect) const noexcept {
    return !arrangePending && arrangedRevision == layout.getRevision() && arranged == rect;
}

void LayoutCache::setArranged(const LayoutContext& layout, const math::Rect2D& rect) noexcept {
    arranged = rect;
    arrangedRevision = layout.getRevision();
    arrangePending = false;
}

void LayoutCache::invalidate() noexcept {
    count = 0;
    next = 0;
    arrangePending = true;
}

} // namespace haylen::ui
