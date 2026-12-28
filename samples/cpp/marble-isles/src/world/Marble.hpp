#pragma once

#include "course/CourseLook.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "world/Stage.hpp"

namespace marble {

// The glass marble. It rolls because it turns: steering spins the ball, and its grip on the ground does the rest.
class Marble final {
  public:
    static constexpr float kRadius = 0.45F;

    Marble(Stage& owner, haylen::math::Vec3 start, const CourseLook& look);

    // Spins the ball toward a direction of the world, whose length from 0 to 1 says how hard, before each step of the physics.
    void steer(haylen::math::Vec2 direction, float seconds);

    // Leaves the ground, when the marble lies on it or left it a moment ago, and returns whether it did.
    bool hop();

    // Replaces the speed of the marble, such as a bumper that throws it.
    void push(haylen::math::Vec3 velocity);
    void place(haylen::math::Vec3 position);
    void setFrozen(bool value);
    void setVisible(bool value);
    void update(float blend);

    [[nodiscard]] haylen::math::Vec3 getPosition() const;
    [[nodiscard]] haylen::math::Vec3 getShownPosition() const noexcept {
        return shownPosition;
    }
    [[nodiscard]] haylen::math::Vec3 getVelocity() const;
    [[nodiscard]] bool isGrounded() const noexcept {
        return grounded;
    }
    [[nodiscard]] const haylen::physics3d::Body3D& getBody() const noexcept {
        return body;
    }

  private:
    // The speed that steering reaches on level ground in meters per second, and how fast it gets there. A slope takes the marble faster.
    static constexpr float kSpeed = 7.8F;
    static constexpr float kPace = 13.0F;

    // How strongly steering cancels the speed across its direction, and how much of it all is left in the air.
    static constexpr float kGrip = 2.6F;
    static constexpr float kAirShare = 0.35F;

    static constexpr float kHopSpeed = 5.3F;
    static constexpr float kLateHop = 0.12F;

    // Finds the ground under the marble. A deck that moves takes the marble along, which rolls on it as it rolls on an island.
    void feelGround(float seconds);

    Stage& stage;
    haylen::physics3d::Body3D body;
    haylen::graphics3d::MeshInstance3D glass;
    haylen::math::Vec3 shownPosition;

    // The velocity of the ground under the marble in this step, which is zero on an island.
    haylen::math::Vec3 groundVelocity;
    float sinceGround = 0.0F;
    bool grounded = false;
};

} // namespace marble
