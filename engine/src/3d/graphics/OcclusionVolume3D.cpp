#include "3d/graphics/OcclusionVolume3D.hpp"

#include <cmath>
#include <cstddef>

namespace haylen::graphics3d {

std::optional<OcclusionVolume3D> OcclusionVolume3D::fromOccluder(const RenderWorld3D::Occluder& occluder, math::Vec3 eye) noexcept {
    const std::array<math::Vec3, 4>& corners = occluder.corners;
    const math::Vec3 face = math::Vec3::cross(corners[1] - corners[0], corners[3] - corners[0]);
    const float area = face.getLength();
    if (area < kMinNormal) {
        return std::nullopt;
    }

    const math::Vec3 normal = face / area;
    const math::Vec3 center = (corners[0] + corners[1] + corners[2] + corners[3]) * 0.25F;
    const float height = math::Vec3::dot(normal, eye - corners[0]);
    const float range = math::Vec3::distance(eye, center);
    if (std::abs(height) < kMinNormal || range < kMinNormal) {
        return std::nullopt;
    }

    // The first plane is the occluder itself, facing away from the eye, and the other four pass through the eye and an edge each, facing the middle of the occluder.
    OcclusionVolume3D volume;
    const math::Vec3 behind = height > 0.0F ? normal * -1.0F : normal;
    volume.planes[0] = {.normal = behind, .distance = math::Vec3::dot(behind, corners[0])};
    for (std::size_t edge = 0; edge < corners.size(); ++edge) {
        const math::Vec3 side = math::Vec3::cross(corners[edge] - eye, corners[(edge + 1) % corners.size()] - eye);
        const float length = side.getLength();
        if (length < kMinNormal) {
            return std::nullopt;
        }

        const math::Vec3 inward = math::Vec3::dot(side, center - eye) > 0.0F ? side / length : side / -length;
        volume.planes[edge + 1] = {.normal = inward, .distance = math::Vec3::dot(inward, eye)};
    }

    volume.cover = area * std::abs(height) / (range * range * range);
    return volume;
}

bool OcclusionVolume3D::hides(const math::Sphere3D& sphere) const noexcept {
    for (const math::Plane3D& plane : planes) {
        if (plane.getSignedDistance(sphere.center) < sphere.radius) {
            return false;
        }
    }
    return true;
}

} // namespace haylen::graphics3d
