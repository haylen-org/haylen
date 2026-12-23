#include "haylen/math/DVec3.hpp"

#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"

namespace haylen::math {

Mat4 DVec3::rebase(const Mat4& transform) const noexcept {
    const Vec3 moved = rebase(transform.getTranslation());
    Mat4 result = transform;
    result.values[12] = moved.x;
    result.values[13] = moved.y;
    result.values[14] = moved.z;
    return result;
}

Plane3D DVec3::rebase(const Plane3D& plane) const noexcept {
    const DVec3 normal = fromVec3(plane.normal);
    return {.normal = plane.normal, .distance = static_cast<float>(plane.distance - (normal.x * x + normal.y * y + normal.z * z))};
}

} // namespace haylen::math
