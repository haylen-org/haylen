#include "haylen/graphics/GizmoView.hpp"

#include <cmath>
#include <stdexcept>

#include "haylen/math/Vec4.hpp"

namespace haylen::graphics {

GizmoView::GizmoView(const math::Mat4& matrix, const math::Rect2D& viewArea) : viewProjection(matrix), area(viewArea) {
    for (std::size_t column = 0; column < 4; ++column) {
        if (!matrix.getColumn(column).isFinite()) {
            throw std::invalid_argument("The view of a gizmo needs a matrix of finite numbers.");
        }
    }
    if (!matrix.isInvertible()) {
        throw std::invalid_argument("The view of a gizmo needs a matrix that has an inverse.");
    }

    checkArea(viewArea);
    inverse = matrix.getInverse();
}

// The frame takes the plane to the destination, the area to the square of clip space with `y` up, and the depth grows slowly along `z` around the middle of its range.
GizmoView GizmoView::flat(const math::Transform2D& frame, const math::Rect2D& viewArea) {
    const math::Mat4 plane = math::Mat4::fromColumns({frame.a, frame.b, 0.0F, 0.0F}, {frame.c, frame.d, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F, 0.0F}, {frame.tx, frame.ty, 0.0F, 1.0F});
    checkArea(viewArea);
    const math::Mat4 device = math::Mat4::fromColumns({2.0F / viewArea.width, 0.0F, 0.0F, 0.0F}, {0.0F, -2.0F / viewArea.height, 0.0F, 0.0F}, {0.0F, 0.0F, kFlatDepthScale, 0.0F}, {-1.0F - 2.0F * viewArea.x / viewArea.width, 1.0F + 2.0F * viewArea.y / viewArea.height, 0.5F, 1.0F});
    return {device * plane, viewArea};
}

std::optional<math::Vec2> GizmoView::project(math::Vec3 point) const noexcept {
    const math::Vec4 clip = viewProjection * math::Vec4::fromVec3(point, 1.0F);
    if (clip.w <= 0.0F) {
        return std::nullopt;
    }

    const math::Vec2 device{clip.x / clip.w, clip.y / clip.w};
    return math::Vec2{area.x + (device.x + 1.0F) * 0.5F * area.width, area.y + (1.0F - device.y) * 0.5F * area.height};
}

math::Ray3D GizmoView::getRay(math::Vec2 point) const {
    return math::Ray3D::fromView(viewProjection, toDevice(point), math::Mat4::DepthRange::ZeroToOne, false);
}

// The ray through the point where the view shows it runs along the line of sight, and a point behind the eye takes the ray through the middle of the view.
math::Vec3 GizmoView::getDirection(math::Vec3 point) const {
    const std::optional<math::Vec2> placed = project(point);
    return getRay(placed.value_or(area.getCenter())).direction;
}

float GizmoView::getUnitLength(math::Vec3 point) const {
    const math::Vec4 clip = viewProjection * math::Vec4::fromVec3(point, 1.0F);
    if (clip.w <= 0.0F) {
        return 0.0F;
    }

    const float depth = clip.z / clip.w;
    const math::Vec2 placed{area.x + (clip.x / clip.w + 1.0F) * 0.5F * area.width, area.y + (1.0F - clip.y / clip.w) * 0.5F * area.height};
    const math::Vec3 beside = unproject(placed + math::Vec2{1.0F, 0.0F}, depth);
    return (beside - unproject(placed, depth)).getLength();
}

math::Vec3 GizmoView::unproject(math::Vec2 point, float depth) const noexcept {
    const math::Vec2 device = toDevice(point);
    const math::Vec4 world = inverse * math::Vec4{device.x, device.y, depth, 1.0F};
    return world.getXyz() / world.w;
}

void GizmoView::checkArea(const math::Rect2D& value) {
    if (!(std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.width) && std::isfinite(value.height)) || value.width <= 0.0F || value.height <= 0.0F) {
        throw std::invalid_argument("The view of a gizmo needs an area of finite numbers with a width and a height above 0.");
    }
}

math::Vec2 GizmoView::toDevice(math::Vec2 point) const noexcept {
    return {(point.x - area.x) / area.width * 2.0F - 1.0F, 1.0F - (point.y - area.y) / area.height * 2.0F};
}

} // namespace haylen::graphics
