#include "haylen/ui/AnchoredLayout.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace haylen::ui {

AnchoredLayout::Result AnchoredLayout::place(const GuiAnchor::Spot& spot, math::Vec2 size, const math::Rect2D& safe) noexcept {
    const math::Vec2 scaled = size * spot.scale;
    const math::Rect2D bounds{spot.point.x - spot.pivot.x * scaled.x, spot.point.y - spot.pivot.y * scaled.y, scaled.x, scaled.y};
    if (!spot.clampToScreen) {
        return {.bounds = bounds, .pivot = spot.point};
    }

    const math::Rect2D kept = getKeptArea(spot, safe);
    if (kept.contains(spot.point)) {
        return slideInside(bounds, spot.point, kept);
    }

    return slideAlongEdge(spot, scaled, kept);
}

math::Rect2D AnchoredLayout::getKeptArea(const GuiAnchor::Spot& spot, const math::Rect2D& safe) noexcept {
    if (spot.area.isEmpty()) {
        return safe;
    }

    const math::Rect2D shared = spot.area.intersection(safe);
    return shared.isEmpty() ? spot.area : shared;
}

// A GUI larger than its area keeps its top-left corner inside it.
AnchoredLayout::Result AnchoredLayout::slideInside(const math::Rect2D& bounds, math::Vec2 pivot, const math::Rect2D& kept) noexcept {
    const float x = std::clamp(bounds.x, kept.x, std::max(kept.x, kept.getRight() - bounds.width));
    const float y = std::clamp(bounds.y, kept.y, std::max(kept.y, kept.getBottom() - bounds.height));
    const math::Vec2 moved{x - bounds.x, y - bounds.y};
    return {.bounds = bounds.translated(moved), .pivot = pivot + moved};
}

// The middle of the GUI runs along the line from the middle of its area toward the point until the GUI and the room of its arrow meet the edge of the area on one axis.
AnchoredLayout::Result AnchoredLayout::slideAlongEdge(const GuiAnchor::Spot& spot, math::Vec2 size, const math::Rect2D& kept) noexcept {
    const math::Vec2 middle = kept.getCenter();
    const math::Vec2 toward = spot.point - middle;
    const math::Vec2 direction = toward.isZero() || !toward.isFinite() ? math::Vec2{0.0F, 1.0F} : toward.getNormalized();
    const float room = spot.arrow ? kArrowSize : 0.0F;
    const math::Vec2 reach{std::max(0.0F, (kept.width - size.x) * 0.5F - room), std::max(0.0F, (kept.height - size.y) * 0.5F - room)};

    float along = std::numeric_limits<float>::max();
    if (direction.x != 0.0F) {
        along = std::min(along, reach.x / std::fabs(direction.x));
    }
    if (direction.y != 0.0F) {
        along = std::min(along, reach.y / std::fabs(direction.y));
    }

    const math::Vec2 center = middle + direction * along;
    const math::Rect2D bounds = math::Rect2D::fromCenter(center, size);
    Result result{.bounds = bounds, .pivot = bounds.getMin() + spot.pivot * size, .clamped = true, .angle = direction.getAngle()};

    // The arrow starts where the line leaves the GUI, on the edge it crosses first.
    float edge = std::numeric_limits<float>::max();
    if (direction.x != 0.0F) {
        edge = std::min(edge, size.x * 0.5F / std::fabs(direction.x));
    }
    if (direction.y != 0.0F) {
        edge = std::min(edge, size.y * 0.5F / std::fabs(direction.y));
    }

    const math::Vec2 base = center + direction * edge;
    const math::Vec2 side = direction.getPerpendicular() * (kArrowSize * kArrowHalfBase);
    result.arrow = {base + direction * kArrowSize, base + side, base - side};
    return result;
}

} // namespace haylen::ui
