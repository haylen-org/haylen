#pragma once

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// How large a point of the screen is in the world, by the camera and the view of the options of a ray, for what keeps its size on the screen.
class PointScale3D final {
  public:
    explicit PointScale3D(const RenderWorld3D::RaycastOptions& options);

    // Whether the options name a camera and the size of its view.
    [[nodiscard]] bool isKnown() const noexcept {
        return known;
    }

    // The meters that a point of the screen covers at the depth of a point of the world, or 0 behind the camera and without one.
    [[nodiscard]] float getMeters(math::Vec3 point) const noexcept;

  private:
    // The least height of a view that tells a scale.
    static constexpr float kLeastHeight = 1e-6F;

    // The row of the camera that measures the depth of a point, times the meters that a point of the screen covers at a depth of 1.
    math::Vec4 depth{};
    bool known = false;
};

} // namespace haylen::graphics3d
