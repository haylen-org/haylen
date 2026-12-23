#include "3d/procedural/ConvexPlan3D.hpp"

#include <algorithm>
#include <limits>

namespace haylen::procedural3d {

ConvexPlan3D ConvexPlan3D::fromOutline(std::span<const math::Vec2> outline, int side) {
    ConvexPlan3D plan;
    for (const math::Vec2 point : outline) {
        if (plan.corners.empty() || (point - plan.corners.back().point).getLength() > kTolerance) {
            plan.corners.push_back({point, side});
        }
    }
    while (plan.corners.size() > 1 && (plan.corners.front().point - plan.corners.back().point).getLength() <= kTolerance) {
        plan.corners.pop_back();
    }

    if (plan.getArea() < 0.0F) {
        std::ranges::reverse(plan.corners);
    }
    return plan;
}

bool ConvexPlan3D::isConvex() const {
    if (isEmpty() || getArea() <= kTolerance) {
        return false;
    }

    for (std::size_t side = 0; side < corners.size(); ++side) {
        const Line line = getLine(side);
        if (std::ranges::any_of(corners, [&line](const Corner& corner) { return line.getDistance(corner.point) > kTolerance; })) {
            return false;
        }
    }
    return true;
}

ConvexPlan3D::Line ConvexPlan3D::getLine(std::size_t corner) const {
    const math::Vec2 along = (getEnd(corner) - corners[corner].point).getNormalized();
    return {corners[corner].point, {along.y, -along.x}};
}

float ConvexPlan3D::getArea() const noexcept {
    // The corners are measured from the first one, so an outline far from the zero of the city keeps its precision.
    float twice = 0.0F;
    for (std::size_t corner = 1; corner + 1 < corners.size(); ++corner) {
        twice += math::Vec2::cross(corners[corner].point - corners[0].point, corners[corner + 1].point - corners[0].point);
    }
    return twice * 0.5F;
}

ConvexPlan3D::Frame ConvexPlan3D::getFrame() const {
    Frame best;
    float bestArea = std::numeric_limits<float>::max();
    for (std::size_t side = 0; side < corners.size(); ++side) {
        const math::Vec2 origin = corners[side].point;
        const math::Vec2 along = (getEnd(side) - origin).getNormalized();
        const math::Vec2 across{-along.y, along.x};
        math::Vec2 low{};
        math::Vec2 high{};
        for (const Corner& corner : corners) {
            const math::Vec2 place{math::Vec2::dot(corner.point - origin, along), math::Vec2::dot(corner.point - origin, across)};
            low = {std::min(low.x, place.x), std::min(low.y, place.y)};
            high = {std::max(high.x, place.x), std::max(high.y, place.y)};
        }

        const math::Vec2 size = high - low;
        if (size.x * size.y < bestArea) {
            bestArea = size.x * size.y;
            const math::Vec2 middle = (low + high) * 0.5F;
            const math::Vec2 center = origin + along * middle.x + across * middle.y;
            best = size.x >= size.y ? Frame{center, along, size.x, size.y} : Frame{center, across, size.y, size.x};
        }
    }
    return best;
}

std::vector<math::Vec2> ConvexPlan3D::getOutline() const {
    std::vector<math::Vec2> outline;
    outline.reserve(corners.size());
    for (const Corner& corner : corners) {
        outline.push_back(corner.point);
    }
    return outline;
}

ConvexPlan3D ConvexPlan3D::cut(const Line& line, int side) const {
    ConvexPlan3D part;
    bool reachesBehind = false;
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const Corner& corner = corners[index];
        const math::Vec2 end = getEnd(index);
        const float distance = line.getDistance(corner.point);
        const float endDistance = line.getDistance(end);
        const bool behind = distance < -kTolerance;
        const bool endsBehind = endDistance < -kTolerance;
        const bool endsAhead = endDistance > kTolerance;
        reachesBehind = reachesBehind || behind;

        // A side that starts on the line and goes ahead of it gives way to the new side.
        if (distance <= kTolerance) {
            part.corners.push_back({corner.point, !behind && endsAhead ? side : corner.side});
        }
        if ((behind && endsAhead) || (distance > kTolerance && endsBehind)) {
            const math::Vec2 crossing = corner.point + (end - corner.point) * (distance / (distance - endDistance));
            part.corners.push_back({crossing, behind ? side : corner.side});
        }
    }

    // A part that only touches the line has no area.
    if (part.isEmpty() || !reachesBehind) {
        part.corners.clear();
    }
    return part;
}

ConvexPlan3D ConvexPlan3D::inset(float distance) const {
    ConvexPlan3D part = *this;
    for (std::size_t index = 0; index < corners.size() && !part.isEmpty(); ++index) {
        const Line line = getLine(index);
        part = part.cut({line.point - line.normal * distance, line.normal}, corners[index].side);
    }
    return part;
}

ConvexPlan3D ConvexPlan3D::outset(float distance) const {
    if (distance <= kTolerance) {
        return *this;
    }

    // The sides cut a rectangle around the result, none of whose own sides stays.
    const Frame frame = getFrame();
    const math::Vec2 along = frame.along * (frame.length * 0.5F + distance * 4.0F);
    const math::Vec2 across = math::Vec2{-frame.along.y, frame.along.x} * (frame.width * 0.5F + distance * 4.0F);
    ConvexPlan3D part{{{frame.center - along - across}, {frame.center + along - across}, {frame.center + along + across}, {frame.center - along + across}}};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const Line line = getLine(index);
        part = part.cut({line.point + line.normal * distance, line.normal}, corners[index].side);
    }

    for (std::size_t index = 0; index < corners.size(); ++index) {
        const math::Vec2 way = getLine((index + corners.size() - 1) % corners.size()).normal + getLine(index).normal;
        if (way.getLength() > kTolerance) {
            const math::Vec2 normal = way.getNormalized();
            part = part.cut({corners[index].point + normal * (distance * 2.0F), normal}, corners[index].side);
        }
    }
    return part;
}

} // namespace haylen::procedural3d
