#include "haylen/3d/graphics/ClipPlanes3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>

namespace haylen::graphics3d {

void ClipPlanes3D::check(std::span<const math::Plane3D> values) {
    if (values.size() > kMaxPlanes) {
        throw std::invalid_argument(std::format("At most {} clip planes cut a surface, not {}.", kMaxPlanes, values.size()));
    }

    constexpr float kTolerance = 1e-3F;
    for (const math::Plane3D& plane : values) {
        if (!std::isfinite(plane.distance) || !(std::abs(plane.normal.getLength() - 1.0F) <= kTolerance)) {
            throw std::invalid_argument("A clip plane needs a normal with a length of 1 and a finite distance.");
        }
    }
}

void ClipPlanes3D::add(std::span<const math::Plane3D> values, Mode mode) {
    if (values.size() > kMaxPlanes - count) {
        throw std::invalid_argument(std::format("At most {} clip planes cut a surface, not {}.", kMaxPlanes, count + values.size()));
    }

    if (values.empty()) {
        return;
    }

    for (const math::Plane3D& plane : values) {
        planes[count] = plane;
        ends |= mode == Mode::Union ? 1U << count : 0U;
        ++count;
    }

    ends |= 1U << (count - 1);
}

// A sphere lies on the kept side of a set once one plane of the set has all of it in front, and on its cut side once every plane has all of it behind.
ClipPlanes3D::Side ClipPlanes3D::classify(const math::Sphere3D& sphere) const noexcept {
    bool kept = true;
    float held = std::numeric_limits<float>::lowest();
    for (std::size_t index = 0; index < count; ++index) {
        held = std::max(held, planes[index].getSignedDistance(sphere.center));
        if (((ends >> index) & 1U) == 0) {
            continue;
        }

        if (held < -sphere.radius) {
            return Side::Cut;
        }

        kept = kept && held >= sphere.radius;
        held = std::numeric_limits<float>::lowest();
    }

    return kept ? Side::Kept : Side::Crossed;
}

} // namespace haylen::graphics3d
