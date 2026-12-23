#include "3d/graphics/FrustumCut3D.hpp"

#include <algorithm>
#include <span>

#include "haylen/math/Plane3D.hpp"

namespace haylen::graphics3d {

// The coefficients of a plane times the matrix measure the points of the thing in meters of the world.
FrustumCut3D::FrustumCut3D(const math::Frustum3D& frustum, const math::Mat4& transform) {
    for (const math::Plane3D& plane : frustum.getPlanes()) {
        const math::Vec4 world = plane.getCoefficients();
        math::Vec4& local = planes[planeCount++];
        local = {math::Vec4::dot(world, transform.getColumn(0)), math::Vec4::dot(world, transform.getColumn(1)), math::Vec4::dot(world, transform.getColumn(2)), math::Vec4::dot(world, transform.getColumn(3))};
    }
}

float FrustumCut3D::getDistance(const math::Vec4& plane, math::Vec3 point) noexcept {
    return math::Vec4::dot(plane, math::Vec4::fromVec3(point, 1.0F));
}

bool FrustumCut3D::holds(math::Vec3 point) const noexcept {
    return std::ranges::all_of(std::span(planes).first(planeCount), [point](const math::Vec4& plane) { return getDistance(plane, point) >= -math::Frustum3D::kTolerance; });
}

// Each plane cuts away the part of the triangle behind it, and the frustum meets the triangle while something is left.
bool FrustumCut3D::meets(const math::Triangle3D& triangle) const noexcept {
    std::array<math::Vec3, kMostCorners> corners{triangle.a, triangle.b, triangle.c};
    std::size_t count = 3;
    for (const math::Vec4& plane : std::span(planes).first(planeCount)) {
        std::array<math::Vec3, kMostCorners> kept{};
        std::size_t keptCount = 0;
        for (std::size_t index = 0; index < count; ++index) {
            const math::Vec3 from = corners[index];
            const math::Vec3 to = corners[(index + 1) % count];
            const float fromDistance = getDistance(plane, from);
            const float toDistance = getDistance(plane, to);
            if (fromDistance >= 0.0F && keptCount < kept.size()) {
                kept[keptCount++] = from;
            }

            if ((fromDistance >= 0.0F) != (toDistance >= 0.0F) && keptCount < kept.size()) {
                kept[keptCount++] = from + (to - from) * (fromDistance / (fromDistance - toDistance));
            }
        }

        if (keptCount == 0) {
            return false;
        }

        corners = kept;
        count = keptCount;
    }

    return true;
}

bool FrustumCut3D::reaches(std::size_t count, core::FunctionRef<math::Triangle3D(std::size_t)> get, bool whole) const {
    for (std::size_t index = 0; index < count; ++index) {
        const math::Triangle3D triangle = get(index);
        const bool reached = whole ? holds(triangle.a) && holds(triangle.b) && holds(triangle.c) : meets(triangle);
        if (reached != whole) {
            return reached;
        }
    }

    return whole && count > 0;
}

} // namespace haylen::graphics3d
