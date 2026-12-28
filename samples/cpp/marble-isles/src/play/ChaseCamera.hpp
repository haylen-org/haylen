#pragma once

#include <memory>

#include "course/Way.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/FollowControl3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "world/Stage.hpp"

namespace marble {

// The camera behind the marble. It turns to where the way leads, so one stick is enough to play, and its arm shortens before anything solid gets between them.
class ChaseCamera final {
  public:
    ChaseCamera(Stage& owner, const Way& path, haylen::math::Vec3 target);

    // Follows a point. The look turns the view away from the way, which it finds back to by itself.
    void update(haylen::math::Vec3 target, float look, float aspect, float seconds);

    // Jumps behind a point, such as after a fall.
    void cut(haylen::math::Vec3 target);

    // Turns a direction of the screen, right and down, into one of the world.
    [[nodiscard]] haylen::math::Vec2 toWorld(haylen::math::Vec2 screen) const;

    [[nodiscard]] const haylen::graphics3d::Camera3D& getCamera() const noexcept {
        return camera;
    }

  private:
    static constexpr float kPitch = -0.47F;
    static constexpr float kArm = 7.6F;

    // How many points of the way ahead of the marble the camera looks at, and how fast it turns there.
    static constexpr std::size_t kAhead = 7;
    static constexpr float kTurnPace = 2.4F;
    static constexpr float kLookReach = 1.1F;

    // The radius of the ball that feels along the arm, wider than the near plane of the camera.
    static constexpr float kProbe = 0.28F;

    void attach(haylen::math::Vec3 target);
    void fit(float aspect);
    [[nodiscard]] std::optional<float> probe(const haylen::math::Ray3D& ray) const;

    Stage& stage;
    const Way& way;
    std::shared_ptr<const haylen::physics3d::CollisionShape3D> feeler;
    haylen::graphics3d::Camera3D camera;
    std::unique_ptr<haylen::graphics3d::FollowControl3D> control;
    float yaw = 0.0F;
    float turned = 0.0F;
};

} // namespace marble
