#include "3d/graphics/SplatKeys3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>

#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Plane3D.hpp"

namespace haylen::graphics3d {

SplatKeys3D::SplatKeys3D(const Sight& sight, const math::Box3D& bounds) {
    // A projection without a far end leaves the sixth plane at 0, which every splat lies inside.
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(sight.viewProjection * sight.model, sight.depthRange);
    const std::span<const math::Plane3D> planes = frustum.getPlanes();
    for (std::size_t index = 0; index < planes.size(); ++index) {
        block.planes[index] = math::Vec4::fromVec3(planes[index].normal, -planes[index].distance);
    }

    const std::array<float, 16>& matrix = sight.model.values;
    for (std::size_t row = 0; row < block.rows.size(); ++row) {
        block.rows[row] = {matrix[row], matrix[row + 4], matrix[row + 8], matrix[row + 12]};
    }

    // A view without perspective measures one axis, the direction it looks along, so the same distance to an eye gives the depth of a splat.
    block.eye = math::Vec4::fromVec3(sight.eye, 0.0F);
    if (sight.along) {
        const math::Vec3 along = *sight.along;
        const std::array<math::Vec4, 3>& rows = block.rows;
        const math::Vec4 depth{rows[0].x * along.x + rows[1].x * along.y + rows[2].x * along.z, rows[0].y * along.x + rows[1].y * along.y + rows[2].y * along.z, rows[0].z * along.x + rows[1].z * along.y + rows[2].z * along.z, rows[0].w * along.x + rows[1].w * along.y + rows[2].w * along.z};
        block.rows = {depth, math::Vec4{}, math::Vec4{}};
        block.eye = {math::Vec3::dot(along, sight.eye), 0.0F, 0.0F, 0.0F};
    }

    // The keys span the distances from the eye that the corners of the bounds reach, no more than the octaves that keep each step below a thousandth of its distance.
    float farthest = std::numeric_limits<float>::min() * 65536.0F;
    for (int corner = 0; corner < 8; ++corner) {
        const math::Vec4 point{(corner & 1) != 0 ? bounds.max.x : bounds.min.x, (corner & 2) != 0 ? bounds.max.y : bounds.min.y, (corner & 4) != 0 ? bounds.max.z : bounds.min.z, 1.0F};
        farthest = std::max(farthest, getDistance(point));
    }

    block.range = {std::log2(farthest), kLastKey / kOctaves, farthest / std::exp2(kOctaves), 0.0F};
}

std::uint16_t SplatKeys3D::measure(const math::Vec4& center) const noexcept {
    const math::Vec4 point{center.x, center.y, center.z, 1.0F};
    for (const math::Vec4& plane : block.planes) {
        if (dot(plane, point) < -center.w) {
            return kHidden;
        }
    }

    const float distance = std::max(getDistance(point), block.range.z);
    return static_cast<std::uint16_t>(std::clamp((block.range.x - std::log2(distance)) * block.range.y, 0.0F, kLastKey));
}

float SplatKeys3D::getDistance(const math::Vec4& point) const noexcept {
    return math::Vec3{dot(block.rows[0], point) - block.eye.x, dot(block.rows[1], point) - block.eye.y, dot(block.rows[2], point) - block.eye.z}.getLength();
}

float SplatKeys3D::dot(const math::Vec4& row, const math::Vec4& point) noexcept {
    return row.x * point.x + row.y * point.y + row.z * point.z + row.w * point.w;
}

} // namespace haylen::graphics3d
