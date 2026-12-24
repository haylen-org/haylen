#include "3d/graphics/PointScale3D.hpp"

#include <algorithm>
#include <optional>

#include "3d/graphics/ObliqueView3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The scale of the projection along the up axis of the camera gives the height of the view at a depth of 1.
PointScale3D::PointScale3D(const RenderWorld3D::RaycastOptions& options) : known(options.camera != nullptr && options.viewSize.x > 0.0F && options.viewSize.y > 0.0F) {
    if (!known) {
        return;
    }

    const std::optional<Camera3D> background = ObliqueView3D::findBackgroundCamera(*options.camera, options.viewSize);
    const Camera3D& camera = background ? *background : *options.camera;
    const math::Mat4 clip = camera.getProjectionMatrix(options.viewSize, math::Mat4::DepthRange::ZeroToOne, false) * camera.getViewMatrix();
    const math::Vec4 above = clip * math::Vec4::fromVec3(camera.getUp(), 0.0F);
    const float height = std::max(options.viewSize.y * math::Vec2{above.x, above.y}.getLength(), kLeastHeight);
    depth = math::Vec4{clip.getColumn(0).w, clip.getColumn(1).w, clip.getColumn(2).w, clip.getColumn(3).w} * (2.0F / height);
}

float PointScale3D::getMeters(math::Vec3 point) const noexcept {
    return std::max(math::Vec4::dot(depth, math::Vec4::fromVec3(point, 1.0F)), 0.0F);
}

} // namespace haylen::graphics3d
