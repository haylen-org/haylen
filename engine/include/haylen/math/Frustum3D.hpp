#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::math {

// The space that a camera sees, bounded by the planes of its view and projection, whose normals point inside.
class Frustum3D final {
  public:
    enum class Containment : std::uint8_t {
        Outside,
        Intersecting,
        Inside,
    };

    // How far outside a plane a point may lie and still count as inside, in the units of the world, so a shape that rests on a plane is never cut by rounding.
    static constexpr float kTolerance = 1e-4F;

    // Returns the frustum of `projection * view`, for the range of depth the projection was built with. A projection without a far end gives five planes.
    [[nodiscard]] static Frustum3D fromMatrix(const Mat4& viewProjection, Mat4::DepthRange depthRange);

    // Returns the planes in the order left, right, bottom, top, near and far.
    [[nodiscard]] std::span<const Plane3D> getPlanes() const noexcept {
        return std::span<const Plane3D>(planes).first(planeCount);
    }

    [[nodiscard]] bool contains(Vec3 point, float tolerance = kTolerance) const noexcept;

    // Tells whether a shape lies wholly inside, crosses a plane or lies wholly outside. The test never calls a shape outside that reaches inside, while a box near a corner of the frustum may count as crossing though it lies outside.
    [[nodiscard]] Containment classify(const Sphere3D& sphere, float tolerance = kTolerance) const noexcept;
    [[nodiscard]] Containment classify(const Box3D& box, float tolerance = kTolerance) const noexcept;

    // Writes the indices of the boxes that are not wholly outside, in order, into `visible` and returns their count, which skips what a camera cannot see in one call, with the vector instructions of the processor where the build has them. A box counts as outside exactly where `classify` says so. Throws `std::invalid_argument` when `visible` holds fewer indices than the boxes or the boxes do not fit in 32 bits of indices.
    std::size_t cull(std::span<const Box3D> boxes, std::span<std::uint32_t> visible, float tolerance = kTolerance) const;

  private:
    [[nodiscard]] Containment classify(Vec3 center, Vec3 halfExtents, float radius, float tolerance) const noexcept;

    std::array<Plane3D, 6> planes{};
    std::size_t planeCount = 0;
};

} // namespace haylen::math

namespace haylen::core {

template <> struct EnumNames<haylen::math::Frustum3D::Containment> : EnumTable<haylen::math::Frustum3D::Containment> {
    static constexpr std::array<Entry, 3> kNames{{{"outside", Value::Outside}, {"intersecting", Value::Intersecting}, {"inside", Value::Inside}}};
};

} // namespace haylen::core
