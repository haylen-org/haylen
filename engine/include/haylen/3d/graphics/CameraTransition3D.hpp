#pragma once

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::graphics3d {

// Blends a camera from where it was when the transition started into where its control places it now, over a time and an easing, so a switch between controls, such as from a fly control to an orbit around what a person picked, glides instead of jumping. A frame applies it after the new control placed the camera.
class CameraTransition3D final {
  public:
    // The seconds that the transition takes and the curve of its blend.
    struct Options {
        float duration = 0.6F;
        math::Easing::Type easing = math::Easing::Type::SineInOut;
    };

    // Keeps the position, the turn and the field of view of the camera to start from. Throws `std::invalid_argument` for a duration that is not a finite number above 0.
    CameraTransition3D(const Camera3D& from, const Options& options);

    // Moves the time of the transition on and blends the camera from the start into its place.
    void apply(Camera3D& camera, float deltaTime);

    // Moves the place that the transition starts from to an origin moved by the offset.
    void shiftOrigin(const math::DVec3& offset) noexcept {
        position = offset.rebase(position);
    }

    [[nodiscard]] bool isFinished() const noexcept {
        return time >= options.duration;
    }
    [[nodiscard]] float getProgress() const noexcept;

  private:
    Options options;
    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    float fieldOfView = 0.0F;
    float time = 0.0F;
};

} // namespace haylen::graphics3d
