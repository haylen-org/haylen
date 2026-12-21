#pragma once

#include <box2d/box2d.h>

#include <cstdint>

#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d::box2d {

class Simulation2D;

// Makes the Box2D joints of a simulation and reads and changes their values in world units, whose types the world checked the joints to have. Every change wakes the bodies of the joint, since Box2D leaves sleeping bodies asleep when a motor or a target changes.
class Joints2D final {
  public:
    using JointValue = physics2d::Simulation2D::JointValue;
    using JointVector = physics2d::Simulation2D::JointVector;
    using JointFlag = physics2d::Simulation2D::JointFlag;

    [[nodiscard]] static std::uint64_t add(Simulation2D& simulation, Joint2D::Type type, std::uint64_t first, std::uint64_t second, const Joint2D::Options& options);
    [[nodiscard]] static Joint2D::Type getType(const Simulation2D& simulation, std::uint64_t id);
    [[nodiscard]] static float getValue(const Simulation2D& simulation, std::uint64_t id, JointValue which);
    static void setValue(Simulation2D& simulation, std::uint64_t id, JointValue which, float value);
    [[nodiscard]] static math::Vec2 getVector(const Simulation2D& simulation, std::uint64_t id, JointVector which);
    static void setVector(Simulation2D& simulation, std::uint64_t id, JointVector which, math::Vec2 value);
    [[nodiscard]] static bool getFlag(const Simulation2D& simulation, std::uint64_t id, JointFlag which);
    static void setFlag(Simulation2D& simulation, std::uint64_t id, JointFlag which, bool value);
    static void setLimits(Simulation2D& simulation, std::uint64_t id, float lower, float upper);

  private:
    // The spring of a motor joint of 10 hertz and a damping ratio of 1 closes most of its gap within a frame, as stiff as a joint that corrects a third of its error in every sub-step.
    static constexpr float kMouseHertz = 4.0F;
    static constexpr float kMouseDampingRatio = 1.0F;
    static constexpr float kMouseAcceleration = 1000.0F;
    static constexpr float kMouseTurnFriction = 0.01F;
    static constexpr float kMotorHertz = 10.0F;
    static constexpr float kMotorDampingRatio = 1.0F;

    // Returns the most torque, in Box2D units, with which a mouse joint keeps its body from spinning around the grabbed point.
    [[nodiscard]] static float getMouseTurnFriction(b2BodyId body, float force);
    [[nodiscard]] static float getSpring(const Simulation2D& simulation, b2JointId joint, JointValue which);
    static void setSpring(const Simulation2D& simulation, b2JointId joint, JointValue which, float value);
    [[nodiscard]] static float getMotor(const Simulation2D& simulation, b2JointId joint, JointValue which);
    static void setMotor(Simulation2D& simulation, b2JointId joint, JointValue which, float value);
    [[nodiscard]] static float getLimit(const Simulation2D& simulation, b2JointId joint, JointValue which);
};

} // namespace haylen::physics2d::box2d
