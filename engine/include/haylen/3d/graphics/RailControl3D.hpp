#pragma once

#include <optional>

#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Spline3D.hpp"

namespace haylen::graphics3d {

// Moves a camera along a rail, a curve in meters, as a dolly of a film or the camera of a scripted ride does. The camera stays at the point of the rail closest to its target while it has one, and the move input drives it along the rail otherwise. It looks at its target, or along the rail without one.
class RailControl3D final : public CameraControl3D {
  public:
    // The meters along the rail where the camera starts, the meters per second that the move input drives, the target to follow and look at, and the seconds over which the camera eases toward its place and its look.
    struct Options {
        float distance = 0.0F;
        float speed = 2.0F;
        std::optional<math::Vec3> target{};
        float smoothing = 0.15F;
    };

    // Throws `std::invalid_argument` for a rail without length, a distance or a target that is not finite, or a speed or smoothing that is not a finite number of 0 or more.
    RailControl3D(math::Spline3D rail, const Options& options);

    void attach(const Camera3D& camera) override;
    void update(Camera3D& camera, const Input& input, float deltaTime) override;
    void shiftOrigin(const math::DVec3& offset) override;

    // The meters along the rail where the camera goes, which a closed rail wraps and an open one keeps within its ends.
    [[nodiscard]] float getDistance() const noexcept {
        return options.distance;
    }
    void setDistance(float value);
    [[nodiscard]] const std::optional<math::Vec3>& getTarget() const noexcept {
        return options.target;
    }
    void setTarget(const std::optional<math::Vec3>& value);
    [[nodiscard]] const math::Spline3D& getRail() const noexcept {
        return rail;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

  private:
    [[nodiscard]] float wrap(float value) const noexcept;

    math::Spline3D rail;
    Options options;
    math::Vec3 position{};
    math::Quat turn = math::Quat::identity();
    bool placed = false;
};

} // namespace haylen::graphics3d
