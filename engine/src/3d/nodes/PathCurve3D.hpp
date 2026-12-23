#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "haylen/3d/nodes/Path3D.hpp"
#include "haylen/math/CurveFrame3D.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::nodes3d {

// The curve of a path with the frames along it, which a path builds once when its points change, so a follower reads its place without walking the curve and without allocating.
class PathCurve3D final {
  public:
    // A place in the space of the path: the direction of travel, and the up at a right angle to it with the tilt of the path.
    struct Place {
        math::Vec3 position{};
        math::Vec3 forward{};
        math::Vec3 up{};
    };

    // Throws `std::invalid_argument` for a curve without a direction somewhere, for more tilts than the curve has joints or for a tilt that is not finite.
    PathCurve3D(math::Spline3D curve, Path3D::Orientation turning, std::span<const float> leans);

    [[nodiscard]] const math::Spline3D& getSpline() const noexcept {
        return spline;
    }
    [[nodiscard]] float getLength() const noexcept {
        return spline.getLength();
    }

    // Returns the place at a distance from the start, which stops at the ends of an open curve and goes around a closed one.
    [[nodiscard]] Place getPlace(float distance) const;

    // Returns the distance from the start to the point of the curve nearest to a point of its space.
    [[nodiscard]] float getClosestDistance(math::Vec3 point) const noexcept;

  private:
    // The frames of each segment between two joints, enough for the direction to follow a tight bend.
    static constexpr std::size_t kFramesPerSegment = 32;
    static constexpr std::size_t kMaxFrames = 65536;

    // A direction this close to the up of the path leaves no up to keep, so the frame carried along the curve gives it.
    static constexpr float kFlatLength = 1e-3F;

    // The halvings that find the distance of a parameter within the precision of a float.
    static constexpr int kSearchSteps = 32;

    [[nodiscard]] float getTilt(float distance) const noexcept;

    math::Spline3D spline;
    Path3D::Orientation orientation;
    std::vector<math::CurveFrame3D> frames;

    // The parameters where one segment of the curve joins the next, both ends included, and the tilt of each one.
    std::vector<float> joints;
    std::vector<float> tilts;
};

} // namespace haylen::nodes3d
