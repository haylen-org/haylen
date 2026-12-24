#include "haylen/2d/graphics/PolygonShape2D.hpp"

#include <cmath>
#include <span>
#include <stdexcept>
#include <utility>

#include "2d/graphics/PolygonTessellation2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"

namespace haylen::graphics2d {

PolygonShape2D::PolygonShape2D(math::RoundedPolygon2D polygon) : start(std::move(polygon)), tessellation(std::make_unique<PolygonTessellation2D>()) {}

PolygonShape2D::PolygonShape2D(math::RoundedPolygon2D from, math::RoundedPolygon2D to) : start(std::move(from)), finish(std::move(to)), tessellation(std::make_unique<PolygonTessellation2D>()) {}

PolygonShape2D::PolygonShape2D(const PolygonShape2D& from, const PolygonShape2D& to) : start(from.capture()), finish(to.capture()), tessellation(std::make_unique<PolygonTessellation2D>()) {}

PolygonShape2D::~PolygonShape2D() = default;

void PolygonShape2D::describe(core::TypeBuilder<PolygonShape2D>& type) {
    type.name("PolygonShape2D");
    type.property<&PolygonShape2D::getProgress, &PolygonShape2D::setProgress>("progress", {.range = {{0.0F, 1.0F}}});
}

void PolygonShape2D::setProgress(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The progress of a morph must be a finite number.");
    }

    progress = value;
}

PolygonShape2D::End PolygonShape2D::capture() const {
    if (!finish || progress == 0.0F) {
        return start;
    }

    if (progress == 1.0F) {
        return *finish;
    }

    math::RoundedPolygon2D::Outline outline;
    const math::Vec2 size = tessellation->getRecentSize();
    tessellation->tracePresent(*this, size, outline);
    scale(outline, {1.0F / size.x, 1.0F / size.y});
    return outline;
}

bool PolygonShape2D::isSameForm(const PolygonShape2D& other) const {
    if (this == &other) {
        return true;
    }

    if (isMorph() != other.isMorph() || !isSameEnd(start, other.start)) {
        return false;
    }

    return !isMorph() || (progress == other.progress && isSameEnd(*finish, *other.finish));
}

// Two outlines that shapes showed count as different, since only a change in progress makes them.
bool PolygonShape2D::isSameEnd(const End& first, const End& second) {
    const auto* polygon = std::get_if<math::RoundedPolygon2D>(&first);
    const auto* other = std::get_if<math::RoundedPolygon2D>(&second);
    return polygon != nullptr && other != nullptr && polygon->getDescription() == other->getDescription();
}

void PolygonShape2D::traceEnds(math::Vec2 size, math::RoundedPolygon2D::Outline& startOutline, math::RoundedPolygon2D::Outline& finishOutline) const {
    traceEnd(start, size, startOutline);
    if (finish) {
        traceEnd(*finish, size, finishOutline);
    }
}

void PolygonShape2D::traceEnd(const End& end, math::Vec2 size, math::RoundedPolygon2D::Outline& outline) {
    if (const auto* polygon = std::get_if<math::RoundedPolygon2D>(&end)) {
        polygon->trace(size, outline);
        return;
    }

    outline = std::get<math::RoundedPolygon2D::Outline>(end);
    scale(outline, size);
}

void PolygonShape2D::scale(math::RoundedPolygon2D::Outline& outline, math::Vec2 factor) noexcept {
    for (math::RoundedPolygon2D::Curve& curve : outline.curves) {
        curve = {.start = curve.start * factor, .first = curve.first * factor, .second = curve.second * factor, .end = curve.end * factor};
    }

    for (math::RoundedPolygon2D::Corner& corner : outline.corners) {
        corner.vertex = corner.vertex * factor;
    }
}

bool PolygonShape2D::contains(const math::Rect2D& area, math::Vec2 point) const {
    return area.width > 0.0F && area.height > 0.0F && tessellation->contains(*this, area.getSize(), point - area.getMin());
}

void PolygonShape2D::trace(const math::Rect2D& area, Path2D& path) const {
    if (!(area.width > 0.0F && area.height > 0.0F)) {
        return;
    }

    if (!area.getMin().isFinite() || !area.getSize().isFinite()) {
        throw std::invalid_argument("A polygon traces its outline into an area of finite numbers.");
    }

    // An area far thinner than it is long, or one at the ends of the range of the numbers, leaves the shape no outline.
    const math::Vec2 corner = area.getMin();
    const std::span<const math::Morph2D::Pair> pairs = tessellation->getPairs(*this, area.getSize());
    if (pairs.empty()) {
        return;
    }

    path.moveTo(corner + pairs.front().at(progress).start);
    for (const math::Morph2D::Pair& pair : pairs) {
        const math::RoundedPolygon2D::Curve curve = pair.at(progress);
        path.cubicTo(corner + curve.first, corner + curve.second, corner + curve.end);
    }

    path.close();
}

} // namespace haylen::graphics2d
