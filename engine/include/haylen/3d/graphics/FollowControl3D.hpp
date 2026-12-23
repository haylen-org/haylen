#pragma once

#include <functional>
#include <optional>

#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::graphics3d {

// Follows a target from behind in the third person on a spring arm: the arm turns around a pivot above the target with the input, eases after the target as it moves, and shortens to stay in front of what the probe finds between the pivot and the camera, such as a wall that a ray of physics reports, so the camera never looks through it.
class FollowControl3D final : public CameraControl3D {
  public:
    // Casts the ray from the pivot toward the camera and answers the distance at which it hits something, or nothing for a clear arm.
    using Probe = std::function<std::optional<float>(const math::Ray3D& ray)>;

    // The target in meters and the offset of the pivot from it, the length of the arm and its limits, the pitch limits in radians, the radians that a point of rotation turns, the share of the length that a step of zoom takes, the meters that the arm keeps from what the probe hits, and the seconds over which the pivot follows the target, the arm turns and the arm grows back after a hit, while it shortens at once.
    struct Options {
        math::Vec3 target{};
        math::Vec3 pivot{0.0F, 1.6F, 0.0F};
        float distance = 4.0F;
        float minDistance = 0.5F;
        float maxDistance = 12.0F;
        float minPitch = -1.2F;
        float maxPitch = 1.2F;
        float rotateSpeed = 0.005F;
        float zoomSpeed = 0.1F;
        float margin = 0.2F;
        float followSmoothing = 0.12F;
        float turnSmoothing = 0.05F;
        float armSmoothing = 0.3F;
        Probe probe{};
    };

    // Throws `std::invalid_argument` for a target or a pivot that is not finite, distances that are not finite numbers above 0 in order, pitch limits outside a right angle up or down or out of order, or speeds, margin or smoothing that are not finite numbers of 0 or more.
    explicit FollowControl3D(Options options);

    void attach(const Camera3D& camera) override;
    void update(Camera3D& camera, const Input& input, float deltaTime) override;
    void shiftOrigin(const math::DVec3& offset) override;

    [[nodiscard]] math::Vec3 getTarget() const noexcept {
        return options.target;
    }
    void setTarget(math::Vec3 value);

    // The length of the arm that the camera reached in the last update, shorter than the asked distance while the probe hits.
    [[nodiscard]] float getArmLength() const noexcept {
        return arm;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

  private:
    Options options;
    math::Vec3 pivot{};
    math::Vec2 goalAngles{};
    math::Vec2 angles{};
    float arm = 0.0F;
};

} // namespace haylen::graphics3d
