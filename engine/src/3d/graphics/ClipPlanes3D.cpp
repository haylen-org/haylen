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

// The distance at which the ray comes in front of a plane decides alone, so a point on a plane never falls behind it by rounding. Each round moves to such a distance and the last one finds every set satisfied, so the rounds never pass the count of the planes.
float ClipPlanes3D::findKept(const math::Ray3D& ray, float from) const noexcept {
    constexpr float kNever = std::numeric_limits<float>::infinity();
    float kept = from;
    for (std::size_t round = 0; round <= count; ++round) {
        float next = kept;
        float first = kNever;
        for (std::size_t index = 0; index < count; ++index) {
            first = std::min(first, findFront(planes[index], ray, kept));
            if (((ends >> index) & 1U) != 0) {
                next = std::max(next, first);
                first = kNever;
            }
        }

        if (next == kept || next == kNever) {
            return next;
        }

        kept = next;
    }

    return kNever;
}

// A set that holds the capped plane alone again, such as the same plane on a camera and on a material, keeps the whole cap.
ClipPlanes3D ClipPlanes3D::getCapPlanes(std::size_t capped) const {
    ClipPlanes3D cut;
    std::size_t first = 0;
    for (std::size_t index = 0; index < count; ++index) {
        if (((ends >> index) & 1U) == 0) {
            continue;
        }

        const std::span<const math::Plane3D> set = getPlanes().subspan(first, index - first + 1);
        const bool own = capped >= first && capped <= index;
        const bool same = set.size() == 1 && set.front() == planes[capped];
        if (!own && !same) {
            cut.add(set, Mode::Intersection);
        }

        for (std::size_t place = first; own && place <= index; ++place) {
            if (place != capped) {
                const math::Plane3D behind{-planes[place].normal, -planes[place].distance};
                cut.add(std::span(&behind, 1), Mode::Union);
            }
        }

        first = index + 1;
    }

    return cut;
}

// The least distance from `from` on at which the ray runs in front of one plane.
float ClipPlanes3D::findFront(const math::Plane3D& plane, const math::Ray3D& ray, float from) noexcept {
    constexpr float kNever = std::numeric_limits<float>::infinity();
    const float height = plane.getSignedDistance(ray.origin);
    const float rate = math::Vec3::dot(plane.normal, ray.direction);
    if (rate == 0.0F) {
        return height >= 0.0F ? from : kNever;
    }

    const float crossing = -height / rate;
    if (rate > 0.0F) {
        return std::max(from, crossing);
    }

    return from <= crossing ? from : kNever;
}

} // namespace haylen::graphics3d
