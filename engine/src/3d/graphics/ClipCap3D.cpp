#include "3d/graphics/ClipCap3D.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The quad faces the cut side. Its `y` runs up along the plane, or to the back on a level one, so a texture stands upright on a wall.
ClipCap3D::ClipCap3D(const Material3D& surface, const ClipPlanes3D& planes, std::size_t index, const math::Sphere3D& body) : material(surface), cut(planes.getCapPlanes(index)) {
    const math::Plane3D& capped = planes.getPlanes()[index];
    plane.add(std::span(&capped, 1), ClipPlanes3D::Mode::Union);

    constexpr float kLevel = 0.999F;
    const math::Vec3 facing = -capped.normal;
    const math::Vec3 up = std::abs(facing.y) < kLevel ? math::Vec3::up() : math::Vec3::forward();
    const math::Vec3 right = math::Vec3::cross(up, facing).getNormalized();
    const math::Vec3 above = math::Vec3::cross(facing, right);

    const float height = capped.getSignedDistance(body.center);
    const float radius = std::sqrt(std::max(body.radius * body.radius - height * height, 0.0F));
    const float across = std::floor(math::Vec3::dot(body.center, right) - radius);
    const float along = std::floor(math::Vec3::dot(body.center, above) - radius);
    while (size + 1 < kSizes && std::ldexp(2.0F, static_cast<int>(size)) < radius * 2.0F + 1.0F) {
        ++size;
    }

    const math::Vec3 corner = right * across + above * along + capped.normal * capped.distance;
    transform = math::Mat4::fromColumns(math::Vec4::fromVec3(right, 0.0F), math::Vec4::fromVec3(above, 0.0F), math::Vec4::fromVec3(facing, 0.0F), math::Vec4::fromVec3(corner, 1.0F));
}

bool ClipCap3D::closes(const ClipPlanes3D& planes, std::size_t index, const math::Sphere3D& body) {
    const float height = planes.getPlanes()[index].getSignedDistance(body.center);
    return std::abs(height) < body.radius && planes.getCapPlanes(index).classify(body) != ClipPlanes3D::Side::Cut;
}

MeshData3D ClipCap3D::makeQuad(std::size_t size) {
    const float width = std::ldexp(2.0F, static_cast<int>(size));
    MeshData3D data;
    data.positions = {{0.0F, 0.0F, 0.0F}, {width, 0.0F, 0.0F}, {width, width, 0.0F}, {0.0F, width, 0.0F}};
    data.normals.assign(data.positions.size(), {0.0F, 0.0F, 1.0F});
    data.tangents.assign(data.positions.size(), {1.0F, 0.0F, 0.0F, 1.0F});
    data.uv0 = {{0.0F, 0.0F}, {width, 0.0F}, {width, -width}, {0.0F, -width}};
    data.uv1 = data.uv0;
    data.barycentrics = {{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    data.recomputeBounds();
    return data;
}

bool ClipCap3D::facesPoint(math::Vec3 eye) const noexcept {
    return plane.getPlanes().front().getSignedDistance(eye) < 0.0F;
}

bool ClipCap3D::facesDirection(math::Vec3 direction) const noexcept {
    return math::Vec3::dot(plane.getPlanes().front().normal, direction) > 0.0F;
}

} // namespace haylen::graphics3d
