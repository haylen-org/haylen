#pragma once

#include <optional>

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

    // Keeps the position, the turn, the lens and the exposure of the camera to start from. Throws `std::invalid_argument` for a duration that is not a finite number above 0.
    CameraTransition3D(const Camera3D& from, const Options& options);

    // Moves the time of the transition on and blends the camera from the start into its place. The position and the turn are those that the control gave the camera in this frame. The field of view, the orthographic size, the exposure and the physical camera go to what the camera held before the transition wrote them, so an app sets them once, and a value that it changes later becomes the new goal.
    // A blend between a physical camera and a plain one shows the plain one through the lens of the other, so what the view shows changes without a jump. Between two projections, or two axes of the field of view, the camera takes its lens at once and only the rest blends. An easing that passes its end moves only the position and the turn past it. Throws `std::invalid_argument` for a time that is not a finite number of 0 or more.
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
    // What a camera sees through besides its place.
    struct Lens {
        float fieldOfView = 0.0F;
        float orthographicSize = 0.0F;
        float exposure = 0.0F;
        std::optional<Camera3D::Physical> physical;
    };

    [[nodiscard]] static Lens readLens(const Camera3D& camera);
    [[nodiscard]] static Camera3D::Physical toPhysical(const Lens& lens, const Lens& other, Camera3D::FovAxis axis);
    void aim(const Camera3D& camera);
    [[nodiscard]] Lens blendLens(const Camera3D& camera, float share) const;

    Options options;
    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    Camera3D::Projection projection = Camera3D::Projection::Perspective;
    Camera3D::FovAxis fovAxis = Camera3D::FovAxis::Vertical;
    Lens start;
    Lens goal;
    std::optional<Lens> written;
    float time = 0.0F;
};

} // namespace haylen::graphics3d
