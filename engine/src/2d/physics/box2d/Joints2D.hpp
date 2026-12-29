#pragma once

#include <box2d/box2d.h>

#include <cstdint>
#include <optional>

#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d::box2d {

class Simulation2D;

// Makes the Box2D joints of a simulation and reads and changes their values in world units, whose types the world checked the joints to have. Every change wakes the bodies of the joint, since Box2D leaves sleeping bodies asleep when a motor or a target changes. A joint to the world holds the ground of the simulation as its first Box2D body and its body as its second, and a target joint holds its second body as its first Box2D body and its first body as its second.
class Joints2D final {
  public:
    using JointValue = physics2d::Simulation2D::JointValue;
    using JointVector = physics2d::Simulation2D::JointVector;

    [[nodiscard]] static std::uint64_t add(Simulation2D& simulation, Joint2D::Type type, std::uint64_t first, std::optional<std::uint64_t> second, const Joint2D::Options& options);
    [[nodiscard]] static Joint2D::Type getType(const Simulation2D& simulation, std::uint64_t id);
    [[nodiscard]] static Joint2D::Load getLoad(b2JointId joint, float scale);
    [[nodiscard]] static float getValue(const Simulation2D& simulation, std::uint64_t id, JointValue which);
    static void setValue(Simulation2D& simulation, std::uint64_t id, JointValue which, float value);
    [[nodiscard]] static math::Vec2 getVector(const Simulation2D& simulation, std::uint64_t id, JointVector which);
    static void setVector(Simulation2D& simulation, std::uint64_t id, JointVector which, math::Vec2 value);
    [[nodiscard]] static Joint2D::Spring getSpring(const Simulation2D& simulation, std::uint64_t id);
    static void setSpring(Simulation2D& simulation, std::uint64_t id, const Joint2D::Spring& value);
    [[nodiscard]] static Joint2D::Motor getMotor(const Simulation2D& simulation, std::uint64_t id);
    static void setMotor(Simulation2D& simulation, std::uint64_t id, const Joint2D::Motor& value);
    static void setLimits(Simulation2D& simulation, std::uint64_t id, float lower, float upper);

    // The friction of a hinge or a slider, which Box2D gives through the motor of the joint at a speed of zero, with what the motor of the app holds meanwhile: whether it drives at a velocity, that velocity and its most torque or force, in the units of Box2D.
    struct Friction {
        std::uint64_t joint = 0;
        float most = 0.0F;
        float speed = 0.0F;
        float strength = 0.0F;

        // One while the motor of the app drives and zero otherwise, as wide as the numbers beside it, so a saved state holds no padding.
        std::uint32_t drives = 0;
    };

    // Tells whether the first body of the joint is its second Box2D body, as in a joint to the world and a target joint, whose second point stays on the ground or on the second body.
    [[nodiscard]] static bool isReversed(Joint2D::Type type, bool hasSecond) noexcept;
    [[nodiscard]] static bool isReversed(const Simulation2D& simulation, b2JointId joint);

  private:
    static constexpr float kTargetFrequency = 4.0F;
    static constexpr float kTargetDamping = 1.0F;
    static constexpr float kTargetAcceleration = 1000.0F;
    static constexpr float kTargetTurnFriction = 0.01F;

    // The spring of a motor joint of 10 hertz and a damping ratio of 1 closes most of its gap within a frame, as stiff as a joint that corrects a third of its error in every sub-step.
    static constexpr float kMotorFrequency = 10.0F;
    static constexpr float kMotorDamping = 1.0F;

    // Returns the most torque, in Box2D units, with which a target joint keeps its body from spinning around the held point.
    [[nodiscard]] static float getTargetTurnFriction(b2BodyId body, float force);

    // Converts a most force or torque between world units and Box2D units by dividing by the factor, where the largest float stays the largest float, a bound that never holds.
    [[nodiscard]] static float toBox2D(float value, float factor);
    [[nodiscard]] static float fromBox2D(float value, float factor);

    // Returns the force or the torque that breaks a joint in Box2D units, where a joint without a limit holds the largest float.
    [[nodiscard]] static float toThreshold(float value, float factor) noexcept;

    // The motor of a hinge or a slider in the units of Box2D.
    struct Drive {
        bool on = false;
        float speed = 0.0F;
        float strength = 0.0F;
    };

    [[nodiscard]] static Drive readDrive(b2JointId joint);
    static void writeDrive(b2JointId joint, const Drive& drive);

    // The motor that the app gave the joint, and the change of it or of the friction, which share the motor of Box2D.
    [[nodiscard]] static Drive getDrive(const Simulation2D& simulation, std::uint64_t id);
    static void setDrive(Simulation2D& simulation, std::uint64_t id, const Drive& drive, float friction);

    // The most torque or force that the friction of a joint holds it with, in the units of Box2D.
    [[nodiscard]] static float getFriction(const Simulation2D& simulation, std::uint64_t id) noexcept;

    // Changes the frequency of the spring of a distance joint and lets its length go or holds it, as its limits, its motor and its spring say now.
    static void setDistanceSpring(b2JointId joint, float frequency);

    [[nodiscard]] static float getLimit(const Simulation2D& simulation, b2JointId joint, JointValue which);
};

} // namespace haylen::physics2d::box2d
