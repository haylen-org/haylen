#include "haylen/2d/graphics/BlurMap2D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics2d {

void BlurMap2D::setStops(std::span<const Stop> values) {
    if (values.empty() || values.size() > kMaxStops) {
        throw std::invalid_argument(std::format("A progressive blur needs from 1 to {} stops.", kMaxStops));
    }

    stops = {};
    std::ranges::copy(values, stops.begin());
    stopCount = values.size();
}

void BlurMap2D::check() const {
    if (stopCount == 0 || stopCount > kMaxStops) {
        throw std::invalid_argument(std::format("A progressive blur needs from 1 to {} stops.", kMaxStops));
    }

    float last = 0.0F;
    for (const Stop& stop : std::span(stops).first(stopCount)) {
        if (!(stop.offset >= last && stop.offset <= 1.0F)) {
            throw std::invalid_argument("The stops of a progressive blur need offsets from 0 to 1 in order.");
        }

        if (!(stop.radius >= 0.0F) || !std::isfinite(stop.radius)) {
            throw std::invalid_argument("The stops of a progressive blur need radii of zero or more.");
        }

        last = stop.offset;
    }

    const math::Vec2 along = to - from;
    if (kind == Kind::Linear && (!std::isfinite(along.x + along.y) || along.isZero())) {
        throw std::invalid_argument("A linear blur needs two different points, one where it starts and one where it ends.");
    }

    if (kind == Kind::Radial && (!std::isfinite(center.x + center.y) || !(reach.x > 0.0F && reach.y > 0.0F) || !std::isfinite(reach.x + reach.y))) {
        throw std::invalid_argument("A radial blur needs a center and a reach above 0.");
    }

    if (area && !(area->width > 0.0F && area->height > 0.0F && std::isfinite(area->x + area->y + area->width + area->height))) {
        throw std::invalid_argument("The area of a progressive blur needs a width and a height above 0.");
    }
}

// Each stop eases the radius of the stops before it toward its own, so a position past a stop keeps nothing of the earlier ones, as the program that reads the map on the GPU does.
float BlurMap2D::getRadius(float position) const noexcept {
    float radius = stops.front().radius;
    for (std::size_t index = 1; index < stopCount; ++index) {
        const float before = stops[index - 1].offset;
        const float share = std::clamp((position - before) / std::max(stops[index].offset - before, kLeastSpan), 0.0F, 1.0F);
        const float eased = share * share * (3.0F - 2.0F * share);
        radius += (stops[index].radius - radius) * eased;
    }

    return radius;
}

float BlurMap2D::getLargestRadius() const noexcept {
    float largest = 0.0F;
    for (const Stop& stop : std::span(stops).first(stopCount)) {
        largest = std::max(largest, stop.radius);
    }

    return largest;
}

float BlurMap2D::getPosition(math::Vec2 share, math::Vec2 size) const noexcept {
    if (kind == Kind::Linear) {
        const std::array<float, 3> line = getLine(size);
        return line[0] * share.x + line[1] * share.y + line[2];
    }

    return kind == Kind::Radial ? ((share - center) / reach).getLength() : 0.0F;
}

std::array<float, 3> BlurMap2D::getLine(math::Vec2 size) const noexcept {
    const math::Vec2 along = (to - from) * size;
    const float squared = std::max(along.x * along.x + along.y * along.y, kLeastSpan);
    const math::Vec2 slope = along * size * (1.0F / squared);
    return {slope.x, slope.y, -(from.x * slope.x + from.y * slope.y)};
}

void BlurMap2D::scale(float factor) noexcept {
    for (Stop& stop : stops) {
        stop.radius *= factor;
    }
}

} // namespace haylen::graphics2d
