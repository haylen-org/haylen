#include "3d/graphics/ClipCap3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The quad faces the cut side. Its `y` runs up along the plane in the frame, or to the back on a level one, so a texture stands upright on a wall. The matrix lies at the middle of the quad and the texture coordinates count in numbers of 64 bits, so a cap far from the origin keeps its place and its pattern. The coordinates leave out whole kilometers, which every texture repeats over whose scale has up to three decimals.
ClipCap3D::ClipCap3D(const Material3D& surface, const ClipPlanes3D& planes, std::size_t index, const ClipGroups3D::Frame& frame, const math::Sphere3D& body) : material(surface), cut(planes.getCapPlanes(index)) {
    const math::Plane3D& capped = planes.getPlanes()[index];
    plane.add(std::span(&capped, 1), ClipPlanes3D::Mode::Union);

    constexpr float kLevel = 0.999F;
    const math::Vec3 facing = -capped.normal;
    const math::Vec3 framed = frame.now.rotation.getInverse().rotate(facing);
    const math::Vec3 up = frame.now.rotation.rotate(std::abs(framed.y) < kLevel ? math::Vec3::up() : math::Vec3::forward());
    const math::Vec3 right = math::Vec3::cross(up, facing).getNormalized();
    const math::Vec3 above = math::Vec3::cross(facing, right);

    const float height = capped.getSignedDistance(body.center);
    const math::Vec3 middle = body.center - capped.normal * height;
    const math::DVec3 offset = math::DVec3::fromVec3(middle) - frame.now.position;
    quad.reach = std::sqrt(std::max(body.radius * body.radius - height * height, 0.0F));
    quad.middle = {measure(offset, right), -measure(offset, above)};

    transform = math::Mat4::fromColumns(math::Vec4::fromVec3(right, 0.0F), math::Vec4::fromVec3(above, 0.0F), math::Vec4::fromVec3(facing, 0.0F), math::Vec4::fromVec3(middle, 1.0F));
    previousTransform = frame.now == frame.before ? transform : getMove(frame) * transform;
}

float ClipCap3D::measure(const math::DVec3& offset, math::Vec3 axis) noexcept {
    constexpr double kPeriod = 1000.0;
    return static_cast<float>(std::remainder(offset.x * axis.x + offset.y * axis.y + offset.z * axis.z, kPeriod));
}

math::Mat4 ClipCap3D::getMove(const ClipGroups3D::Frame& frame) {
    const math::Quat turn = frame.before.rotation * frame.now.rotation.getInverse();
    const math::Vec3 position = frame.before.position.toVec3() - turn.rotate(frame.now.position.toVec3());
    return math::Mat4::compose(position, turn, {1.0F, 1.0F, 1.0F});
}

bool ClipCap3D::closes(const ClipPlanes3D& planes, std::size_t index, const math::Sphere3D& body) {
    const float height = planes.getPlanes()[index].getSignedDistance(body.center);
    return std::abs(height) < body.radius && planes.getCapPlanes(index).classify(body) != ClipPlanes3D::Side::Cut;
}

MeshData3D ClipCap3D::makeQuads(std::size_t count) {
    MeshData3D data;
    const std::size_t vertices = count * kCorners.size();
    data.positions.resize(vertices);
    data.uv0.resize(vertices);
    data.normals.assign(vertices, {0.0F, 0.0F, 1.0F});
    data.tangents.assign(vertices, {1.0F, 0.0F, 0.0F, 1.0F});
    for (std::size_t place = 0; place < count; ++place) {
        const auto first = static_cast<std::uint32_t>(place * kCorners.size());
        const auto firstIndex = static_cast<std::uint32_t>(data.indices.size());
        data.barycentrics.insert(data.barycentrics.end(), {{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F}});
        data.indices.insert(data.indices.end(), {first, first + 1, first + 2, first, first + 2, first + 3});
        data.submeshes.push_back({.firstIndex = firstIndex, .indexCount = 6});
    }

    data.uv1 = data.uv0;
    return data;
}

void ClipCap3D::placeQuads(std::span<const Quad> quads, MeshData3D& data) noexcept {
    std::size_t vertex = 0;
    for (const Quad& quad : quads) {
        for (const math::Vec2 corner : kCorners) {
            const math::Vec2 place = corner * quad.reach;
            data.positions[vertex] = {place.x, place.y, 0.0F};
            data.uv0[vertex] = {quad.middle.x + place.x, quad.middle.y - place.y};
            data.uv1[vertex] = data.uv0[vertex];
            ++vertex;
        }
    }
}

bool ClipCap3D::facesPoint(math::Vec3 eye) const noexcept {
    return plane.getPlanes().front().getSignedDistance(eye) < 0.0F;
}

bool ClipCap3D::facesDirection(math::Vec3 direction) const noexcept {
    return math::Vec3::dot(plane.getPlanes().front().normal, direction) > 0.0F;
}

} // namespace haylen::graphics3d
