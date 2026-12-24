#include "3d/graphics/ObliqueView3D.hpp"

#include <algorithm>
#include <array>

#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The corners stand in the space of the camera, where one without an end has a direction in place of a point, so the plane measures both alike.
bool ObliqueView3D::reachesPlane(const Camera3D& camera, math::Vec2 size) {
    if (!camera.obliquePlane) {
        return true;
    }

    Camera3D whole = camera;
    whole.obliquePlane.reset();
    whole.jitter = {};
    const math::Mat4 inverse = whole.getProjectionMatrix(size, math::Mat4::DepthRange::ZeroToOne, false).getInverse();
    const math::Plane3D& plane = *camera.obliquePlane;
    const math::Vec3 normal = camera.getOrientation().getInverse().rotate(plane.normal);
    const math::Vec4 local = math::Plane3D{normal, plane.distance - math::Vec3::dot(plane.normal, camera.position)}.getCoefficients();
    if (local.w >= 0.0F) {
        return true;
    }

    const std::array<math::Vec2, 4> corners{math::Vec2{-1.0F, -1.0F}, math::Vec2{1.0F, -1.0F}, math::Vec2{-1.0F, 1.0F}, math::Vec2{1.0F, 1.0F}};
    // clang-format off
    return std::ranges::any_of(corners, [&inverse, &local](math::Vec2 corner) {
        const math::Vec4 end = inverse * math::Vec4{corner.x, corner.y, 1.0F, 1.0F};
        return math::Vec4::dot(local, end) > math::Vec3{end.x, end.y, end.z}.getLength() * kLeastShare;
    });
    // clang-format on
}

std::optional<Camera3D> ObliqueView3D::findBackgroundCamera(const Camera3D& camera, math::Vec2 size) {
    if (reachesPlane(camera, size)) {
        return std::nullopt;
    }

    Camera3D background = camera;
    background.obliquePlane.reset();
    background.layers = 0;
    return background;
}

} // namespace haylen::graphics3d
