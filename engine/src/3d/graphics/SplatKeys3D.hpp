#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The keys that order the splats of a cloud for one eye from the farthest to the nearest, by the distance of their centers from the eye, as `KHR_gaussian_splatting` sorts them: 0 for the farthest splat, more by equal steps of the logarithm of the distance, so a near splat keeps the finest steps in meters, and the last key for a splat that lies wholly outside the view. The sort of the CPU and the compute programs of `splatsort3d` measure the same keys.
class SplatKeys3D final {
  public:
    // Where a view sees the cloud from: the matrix from the cloud to the world, the matrix from the world to clip space with the range of depth of its projection, the eye in the world, and the direction that a view without perspective looks along, whose splats sort by their distance along it, since no eye stands closer to some of them.
    struct Sight {
        math::Mat4 model = math::Mat4::identity();
        math::Mat4 viewProjection = math::Mat4::identity();
        math::Mat4::DepthRange depthRange = math::Mat4::DepthRange::ZeroToOne;
        math::Vec3 eye{};
        std::optional<math::Vec3> along{};

        friend bool operator==(const Sight&, const Sight&) = default;
    };

    // The uniform block `splatsort3d_sight`: the planes of the view in the space of the cloud, which point into the view, the rows of the matrix of the cloud into the world and the eye, or the row of the distance along a view without perspective and the distance of its eye, and the logarithm of the farthest distance with the steps of an octave and the shortest distance.
    struct Block {
        std::array<math::Vec4, 6> planes{};
        std::array<math::Vec4, 3> rows{};
        math::Vec4 eye{};
        math::Vec4 range{};
    };

    static constexpr std::uint16_t kHidden = 65535;

    // The bounds lie in the space of the cloud and hold every center.
    SplatKeys3D(const Sight& sight, const math::Box3D& bounds);

    // The key of a splat with its center in the space of the cloud and the radius of its cutoff in the last number.
    [[nodiscard]] std::uint16_t measure(const math::Vec4& center) const noexcept;

    [[nodiscard]] const Block& getBlock() const noexcept {
        return block;
    }

  private:
    static constexpr float kLastKey = 65534.0F;
    static constexpr float kOctaves = 16.0F;

    [[nodiscard]] float getDistance(const math::Vec4& point) const noexcept;
    [[nodiscard]] static float dot(const math::Vec4& row, const math::Vec4& point) noexcept;

    Block block;
};

} // namespace haylen::graphics3d
