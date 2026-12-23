#pragma once

#include <array>
#include <cstddef>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Triangle3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The planes of a frustum in the space of a thing that a matrix places in the world, which tell what triangles of the thing the frustum reaches.
class FrustumCut3D final {
  public:
    FrustumCut3D(const math::Frustum3D& frustum, const math::Mat4& transform);

    // Whether the frustum holds the point, with the tolerance of `math::Frustum3D`.
    [[nodiscard]] bool holds(math::Vec3 point) const noexcept;

    // Whether a part of the triangle lies inside the frustum, also when no corner of it does.
    [[nodiscard]] bool meets(const math::Triangle3D& triangle) const noexcept;

    // Whether the frustum reaches one of the triangles, or holds every one of them for a whole thing.
    [[nodiscard]] bool reaches(std::size_t count, core::FunctionRef<math::Triangle3D(std::size_t)> get, bool whole) const;

  private:
    // A triangle gains at most one corner from each plane that cuts it.
    static constexpr std::size_t kMostPlanes = 6;
    static constexpr std::size_t kMostCorners = 3 + kMostPlanes;

    // How far in front of the plane the point lies in meters of the world.
    [[nodiscard]] static float getDistance(const math::Vec4& plane, math::Vec3 point) noexcept;

    std::array<math::Vec4, kMostPlanes> planes{};
    std::size_t planeCount = 0;
};

} // namespace haylen::graphics3d
