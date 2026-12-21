#pragma once

#include <optional>

#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {

// How a gizmo sees the world: the matrix that takes a point of the world to the clip space of a view, with depth from 0 at the near plane to 1 at the far plane, and the area of the destination that the view covers, in the units of the destination, such as the design units of the screen. A gizmo of 3D takes it from its camera through `graphics3d::Gizmo3D::getView`, and the inspector of the engine from the frame of a thing of 2D through `flat`.
class GizmoView final {
  public:
    // Throws `std::invalid_argument` for a matrix that is not finite or has no inverse, or an area that is empty or not finite.
    GizmoView(const math::Mat4& matrix, const math::Rect2D& viewArea);

    // The depth in clip space per meter of a flat view, small enough that every thing of 2D lies between its near and far planes.
    static constexpr float kFlatDepthScale = 1.0e-4F;

    // A view of the plane of a thing of 2D, whose frame takes the points of the plane to the destination, seen along positive `z`, so `x` and `y` run along the plane and `z` points into the screen. Throws `std::invalid_argument` for a frame without an inverse or an area that `GizmoView` refuses.
    [[nodiscard]] static GizmoView flat(const math::Transform2D& frame, const math::Rect2D& viewArea);

    // Where a point of the world lands in the destination, or nothing for a point on or behind the plane of the eye.
    [[nodiscard]] std::optional<math::Vec2> project(math::Vec3 point) const noexcept;

    // The ray that the view sees through a point of the destination, from its near plane.
    [[nodiscard]] math::Ray3D getRay(math::Vec2 point) const;

    // The direction from the eye toward a point of the world, along which the view sees it, which is the same everywhere in a view without perspective.
    [[nodiscard]] math::Vec3 getDirection(math::Vec3 point) const;

    // The length in the world of one unit of the destination across the view at the depth of a point, which keeps something the same size on the screen at any distance, or 0 for a point behind the eye.
    [[nodiscard]] float getUnitLength(math::Vec3 point) const;

    [[nodiscard]] const math::Mat4& getViewProjection() const noexcept {
        return viewProjection;
    }
    [[nodiscard]] const math::Rect2D& getArea() const noexcept {
        return area;
    }

  private:
    // The point of the world at a point of the destination and a depth of clip space.
    [[nodiscard]] math::Vec3 unproject(math::Vec2 point, float depth) const noexcept;
    [[nodiscard]] math::Vec2 toDevice(math::Vec2 point) const noexcept;
    static void checkArea(const math::Rect2D& value);

    math::Mat4 viewProjection;
    math::Mat4 inverse;
    math::Rect2D area;
};

} // namespace haylen::graphics
