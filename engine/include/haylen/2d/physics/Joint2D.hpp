#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class Body2D;
class PhysicsWorld2D;

// Handle to a joint between two bodies of a 2D world, or between a body and the world, in world units and radians. It reports `false` from `isValid` once the joint, one of its bodies or its world is destroyed, and throws `std::logic_error` when used after that, as it does for a member that the type of the joint lacks.
class Joint2D final {
  public:
    // A fixed joint glues two bodies, a distance joint keeps them at a length or within a range of lengths, a hinge turns them around a point, a slider moves them along an axis, a wheel turns its body freely on a suspension along an axis, a target joint pulls a point of its body toward a target, a motor joint drives the second body toward an offset and an angle from the first, and a filter joint only keeps its two bodies from colliding with each other.
    enum class Type : std::uint8_t {
        Fixed,
        Distance,
        Hinge,
        Slider,
        Wheel,
        Target,
        Motor,
        Filter,
    };

    // A motor of velocity drives the joint at its target speed, and a motor of position drives it toward its target place through its spring.
    enum class MotorState : std::uint8_t {
        Off,
        Velocity,
        Position,
    };

    // A spring has its frequency in hertz and the ratio of its damping, where 1 stops it without a bounce.
    struct Spring {
        float frequency = 0.0F;
        float damping = 0.0F;

        [[nodiscard]] friend bool operator==(const Spring&, const Spring&) noexcept = default;
    };

    // A motor of velocity drives at most its force along an axis and its torque around one, at its target velocity in world units or radians per second. A motor of position pulls toward its target position in world units or radians through its spring, which needs a frequency above 0, without a bound, and takes no target velocity. The limits of the joint stop both, and a target position past a limit counts as that limit. Hinges and sliders take both, and wheels and distance joints drive only at a velocity. A target joint pulls with at most `maxForce` and a motor joint with at most `maxForce` and `maxTorque`, whatever the state.
    struct Motor {
        MotorState state = MotorState::Off;
        float targetVelocity = 0.0F;
        float targetPosition = 0.0F;
        float maxForce = std::numeric_limits<float>::max();
        float maxTorque = std::numeric_limits<float>::max();
        Spring spring{.frequency = 2.0F, .damping = 1.0F};

        [[nodiscard]] friend bool operator==(const Motor&, const Motor&) noexcept = default;
    };

    // The force and torque that the joint held its bodies with in the last step, in world units.
    struct Load {
        float force = 0.0F;
        float torque = 0.0F;
    };

    struct Options;

    Joint2D() = default;
    // A handle remembers the key of its world, so it turns invalid once that world is destroyed, even after a new world takes its slot.
    Joint2D(PhysicsWorld2D* owner, std::uint64_t handle) noexcept;

    // Registers the properties of a joint, which plugins reach through `haylen.core.Types`. A property that the type of a joint lacks throws as its getter does, and the inspector shows those that every joint has.
    static void describe(core::TypeBuilder<Joint2D>& type);

    [[nodiscard]] bool isValid() const noexcept;

    // Destroys the joint. Destroying a destroyed joint does nothing.
    void destroy();

    [[nodiscard]] Type getType() const;
    [[nodiscard]] Body2D getFirst() const;

    // The second body, or nothing for a joint that holds its body to the world.
    [[nodiscard]] std::optional<Body2D> getSecond() const;

    // Where the joint holds the first body and the second body, or the world, in the world now, which is where a rope or a spring between them is drawn.
    [[nodiscard]] math::Vec2 getPoint() const;
    [[nodiscard]] math::Vec2 getSecondPoint() const;

    // A joint that is not enabled holds nothing until it is enabled again, and keeps its settings and the pose that it measures from. Its bodies still pass through each other unless `collideConnected` lets them collide.
    [[nodiscard]] bool isEnabled() const;
    void setEnabled(bool value);

    [[nodiscard]] Load getLoad() const;

    // How far the points and the angles of the joint drifted apart, in world units and radians.
    [[nodiscard]] float getLinearSeparation() const;
    [[nodiscard]] float getAngularSeparation() const;

    // The spring that holds the joint together, 60 hertz and a damping ratio of 2 by default. A softer spring makes the joint give. Throws `std::invalid_argument` for a frequency that is not positive or a damping ratio that is negative.
    [[nodiscard]] Spring getConstraintSpring() const;
    void setConstraintSpring(const Spring& value);

    // Throws `std::invalid_argument` for a limit that is negative or not a number.
    [[nodiscard]] std::optional<float> getBreakForce() const;
    void setBreakForce(std::optional<float> value);
    [[nodiscard]] std::optional<float> getBreakTorque() const;
    void setBreakTorque(std::optional<float> value);

    // The point in the world that a target joint pulls toward.
    [[nodiscard]] math::Vec2 getTarget() const;
    void setTarget(math::Vec2 value);

    // What the joint reached in the last step: the angle of a hinge from the pose at creation, the position of a slider along its axis and the length of a distance joint.
    [[nodiscard]] float getAngle() const;
    [[nodiscard]] float getPosition() const;
    [[nodiscard]] float getLength() const;

    // The limits of a hinge in radians, of a slider or a wheel along its axis and of the length of a distance joint, in world units. Setting them turns them on. Throws `std::invalid_argument` for a lower limit above the upper one, and for the limits of a hinge beyond 0.99 pi radians.
    [[nodiscard]] float getLower() const;
    [[nodiscard]] float getUpper() const;
    void setLimits(float lower, float upper);

    // The motor of a hinge, a slider, a wheel or a distance joint, and the most force and torque of a target joint or a motor joint. Throws `std::invalid_argument` for a motor that the type of the joint cannot drive or values out of their range.
    [[nodiscard]] Motor getMotor() const;
    void setMotor(const Motor& value);

    // The friction that holds a hinge with up to that torque or a slider with up to that force, in world units, while its motor is off or pulls toward a position, beside the spring of that motor. A motor of velocity takes its place. Throws `std::invalid_argument` for a friction that is negative or not finite.
    [[nodiscard]] float getFriction() const;
    void setFriction(float value);

    // The force or torque the motor used in the last step, of sliders and distance joints and of hinges and wheels.
    [[nodiscard]] float getMotorForce() const;
    [[nodiscard]] float getMotorTorque() const;

    // The spring of a fixed joint, which a frequency of 0 makes rigid, of a distance joint toward its rest length, of the suspension of a wheel, which slides freely without one, and of the pull of a target joint and a motor joint. Throws `std::invalid_argument` for a frequency or a damping ratio that is negative.
    [[nodiscard]] Spring getSpring() const;
    void setSpring(const Spring& value);

    // The length that a distance joint holds, or that its spring pulls toward. Throws `std::invalid_argument` for a length shorter than 0.005 meters.
    [[nodiscard]] float getRestLength() const;
    void setRestLength(float value);

    // Motor joints only: the offset of the second body from the first in the space of the first, and the angle between them.
    [[nodiscard]] math::Vec2 getLinearOffset() const;
    void setLinearOffset(math::Vec2 value);
    [[nodiscard]] float getAngularOffset() const;
    void setAngularOffset(float value);

    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }
    [[nodiscard]] std::uint64_t getWorldKey() const noexcept {
        return worldKey;
    }
    [[nodiscard]] PhysicsWorld2D* getWorld() const noexcept {
        return world;
    }
    [[nodiscard]] bool operator==(const Joint2D& other) const noexcept {
        return worldKey == other.worldKey && id == other.id;
    }

  private:
    // Returns the world of a live joint. Throws `std::logic_error` once the world or the joint was destroyed.
    [[nodiscard]] PhysicsWorld2D& checkedWorld() const;
    // Returns the world when the joint is one of the types, and throws `std::logic_error` with the message otherwise.
    [[nodiscard]] PhysicsWorld2D& checkedWorld(std::initializer_list<Type> types, const char* message) const;

    PhysicsWorld2D* world = nullptr;
    std::uint64_t worldKey = 0;
    std::uint64_t id = 0;
};

// Every point and axis is in world space as the bodies stand when the joint is made, and the second point of a joint that names none is the first one. The angles, positions, limits and motors measure the second body against the first, and the body against the world in a joint to the world, whose point goes with the body and whose second point stays in the world. The axis is the axis of a slider and of the suspension of a wheel. Limits come both or neither: unset limits leave a hinge, a slider and a wheel free and keep a distance joint at its rest length, which is the distance between its points unless `restLength` gives one, while set limits let a distance joint move between them. A target joint pulls toward its second point, with 4 hertz, a damping ratio of 1 and enough force to accelerate its body at a thousand meters per second squared unless its spring and motor set them, and a motor joint drives the second body on a spring of 10 hertz and a damping ratio of 1 unless its spring sets one, toward the offset and angle it has from the first when made. A joint with a break force or torque is destroyed by the first step that loads it past one of them in a sub-step, and the world records the break. The friction holds a hinge or a slider as `setFriction` does.
struct Joint2D::Options {
    math::Vec2 point{};
    std::optional<math::Vec2> secondPoint{};
    math::Vec2 axis{1.0F, 0.0F};
    std::optional<float> lower{};
    std::optional<float> upper{};
    Motor motor{};
    float friction = 0.0F;
    Spring spring{};
    float restLength = 0.0F;
    bool collideConnected = false;
    bool enabled = true;
    std::optional<float> breakForce{};
    std::optional<float> breakTorque{};
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Joint2D::Type> : EnumTable<haylen::physics2d::Joint2D::Type> {
    static constexpr std::array<Entry, 8> kNames{{{"fixed", Value::Fixed}, {"distance", Value::Distance}, {"hinge", Value::Hinge}, {"slider", Value::Slider}, {"wheel", Value::Wheel}, {"target", Value::Target}, {"motor", Value::Motor}, {"filter", Value::Filter}}};
};

template <> struct EnumNames<haylen::physics2d::Joint2D::MotorState> : EnumTable<haylen::physics2d::Joint2D::MotorState> {
    static constexpr std::array<Entry, 3> kNames{{{"off", Value::Off}, {"velocity", Value::Velocity}, {"position", Value::Position}}};
};

} // namespace haylen::core
