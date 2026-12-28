#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Core/StreamIn.h>
#include <Jolt/Core/StreamOut.h>
#include <Jolt/Physics/Constraints/MotorSettings.h>
#include <Jolt/Physics/Constraints/PathConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/SpringSettings.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "3d/physics/jolt/ContactFilter3D.hpp"
#include "3d/physics/jolt/JointRows3D.hpp"
#include "3d/physics/jolt/MotorAim3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"

namespace haylen::physics3d::jolt {

// The joints of a world, each a constraint of Jolt in a slot with a generation, so the id of a destroyed joint never names the joint that takes its slot. A joint whose bodies do not collide with each other lists its pair in the contact filter of the world.
class Joints3D final {
  public:
    using BodyId = physics3d::Simulation3D::BodyId;
    using JointId = physics3d::Simulation3D::JointId;

    Joints3D(JPH::PhysicsSystem& physics, ContactFilter3D& filter) noexcept : system(physics), contacts(filter) {}

    Joints3D(const Joints3D&) = delete;
    Joints3D& operator=(const Joints3D&) = delete;

    [[nodiscard]] JointId create(Joint3D::Type type, BodyId first, std::optional<BodyId> second, const Joint3D::Options& options);
    void destroy(JointId id);

    // Destroys every joint that holds the body, before the body goes.
    void destroyJointsOf(BodyId body);

    // Wakes the bodies of every joint of the body, which moved or came into the simulation or left it without them hearing of it.
    void wakeBodiesOf(BodyId body) const;

    [[nodiscard]] bool isValid(JointId id) const noexcept;

    // Fills `ids` with every joint in the order of its slot.
    void collect(std::vector<JointId>& ids) const;
    [[nodiscard]] Joint3D::Type getType(JointId id) const;
    [[nodiscard]] std::pair<BodyId, std::optional<BodyId>> getBodies(JointId id) const;
    [[nodiscard]] bool isEnabled(JointId id) const;
    void setEnabled(JointId id, bool value);
    [[nodiscard]] int getPriority(JointId id) const;
    void setPriority(JointId id, int value);

    // The load of the last step, from the impulses the solver gave the joint in the last collision step, whose time is `subStep`.
    [[nodiscard]] Joint3D::Load getLoad(JointId id, float subStep) const;

    [[nodiscard]] float getValue(JointId id, Joint3D::Value which) const;
    void setValue(JointId id, Joint3D::Value which, float value);
    void setLimits(JointId id, float lower, float upper);
    [[nodiscard]] Joint3D::Spring getLimitSpring(JointId id) const;
    void setLimitSpring(JointId id, const Joint3D::Spring& value);
    [[nodiscard]] Joint3D::Motor getMotor(JointId id, Joint3D::MotorSlot slot) const;
    void setMotor(JointId id, Joint3D::MotorSlot slot, const Joint3D::Motor& value);
    [[nodiscard]] math::Quat getTargetRotation(JointId id) const;
    void setTargetRotation(JointId id, const math::Quat& value);
    [[nodiscard]] math::Vec3 getTargetAngularVelocity(JointId id) const;
    void setTargetAngularVelocity(JointId id, math::Vec3 value);
    [[nodiscard]] Joint3D::AxisSettings getAxis(JointId id, Joint3D::Axis axis) const;
    void setAxis(JointId id, Joint3D::Axis axis, const Joint3D::AxisSettings& value);

    // Fills `rows` with the degrees that the enabled joints of the body hold it at, in the order of their slots, as `Simulation3D::readJointRows` describes.
    void readRows(BodyId body, std::vector<Simulation3D::JointRow>& rows) const;

    // Takes the load that the solve of an articulation held the joint with in this step, as `Simulation3D::markJointSolved` describes.
    void markSolved(JointId id, const Simulation3D::Forces& load);

    // Leaves the joints that the articulations solved and those of a body that is not enabled out of the step that comes, and forgets the loads of those they no longer solve, before the step. Aims every motor within the limits of its joint for the `seconds` of the step.
    void beginStep(float seconds);

    // Gives the step after the joints that the step that ended went without.
    void endStep();

    // Moves the points of the joints of the body in its space as its center of mass moved, which Jolt holds them around, so they stay where they are on the body.
    void followCenter(BodyId body, JPH::Vec3Arg moved);

    // Writes the settings of every joint, which the app changes while a world runs and Jolt leaves out of its states, and takes them back before the state of the constraints.
    void saveSettings(JPH::StreamOut& stream) const;
    void restoreSettings(JPH::StreamIn& stream);

    // Mixes the joints that a state needs to match.
    void hashLayout(JPH::StreamOut& hash) const;

  private:
    // A joint in its slot: the constraint, the bodies it holds, the motors, springs, targets and axes as the app set them, which the constraint follows, the hinges, or the hinge and the slider, that a gear or a rack and pinion follows, how a body on a path turns and the share of the path where it started, as Jolt measures it, the angle of a cone, of which Jolt keeps the cosine alone, the load that the solve of articulations held the joint with, which the world leaves out of the step that comes while `solvedNext` holds, and whether the step that runs goes without it.
    struct Record {
        JPH::Ref<JPH::TwoBodyConstraint> constraint;
        Joint3D::Type type = Joint3D::Type::Fixed;
        BodyId first = 0;
        std::optional<BodyId> second;
        bool collideConnected = false;
        std::uint32_t generation = 0;
        Joint3D::Motor main{};
        Joint3D::Motor swing{};
        std::array<Joint3D::AxisSettings, 6> axes{};
        Joint3D::Spring limitSpring{};
        math::Quat targetRotation = math::Quat::identity();
        math::Vec3 targetAngularVelocity{};
        float ratio = 1.0F;
        std::array<JPH::Ref<JPH::TwoBodyConstraint>, 2> parts{};
        Joint3D::PathRotation pathRotation = Joint3D::PathRotation::Free;
        float pathStart = 0.0F;
        float halfConeAngle = 0.0F;
        std::optional<Simulation3D::Forces> solvedLoad{};
        bool solvedNext = false;
        bool leftOut = false;
    };

    // The settings of a joint as a saved state keeps them, with the points of the joint in the spaces of its two bodies of Jolt and the fixed points of a pulley. A setting that the type of the joint lacks stays at zero.
    struct Settings {
        int priority = 0;
        float lower = 0.0F;
        float upper = 0.0F;
        float friction = 0.0F;
        float halfConeAngle = 0.0F;
        float planeHalfConeAngle = 0.0F;
        Joint3D::Spring limitSpring{};
        Joint3D::Motor main{};
        Joint3D::Motor swing{};
        std::array<Joint3D::AxisSettings, 6> axes{};
        math::Quat targetRotation = math::Quat::identity();
        math::Vec3 targetAngularVelocity{};
        std::array<math::Vec3, 2> points{};
        std::array<math::Vec3, 2> fixedPoints{};
        std::optional<Simulation3D::Forces> solvedLoad{};
    };

    // How the second frame of a constraint stands in the first: its rotation, and its place along the axes of the first.
    struct Frame {
        math::Quat rotation = math::Quat::identity();
        math::Vec3 move{};
    };

    static constexpr JointId kIndexBits = 32;
    static constexpr JointId kIndexMask = (JointId{1} << kIndexBits) - 1;

    // A path takes this many samples for each segment of its spline, within these bounds.
    static constexpr std::size_t kSamplesPerSegment = 16;
    static constexpr std::size_t kMinPathSamples = 8;
    static constexpr std::size_t kMaxPathSamples = 1024;

    [[nodiscard]] static JPH::SpringSettings toJolt(const Joint3D::Spring& value) noexcept;
    [[nodiscard]] static JPH::MotorSettings toJolt(const Joint3D::Motor& value) noexcept;
    [[nodiscard]] static JPH::EMotorState toJolt(Joint3D::MotorState value) noexcept;
    [[nodiscard]] static JPH::EPathRotationConstraintType toJolt(Joint3D::PathRotation value) noexcept;

    // The space of a joint has its `x` along the axis and its `y` along the normal, while Jolt puts the normal of a swing twist joint, its plane axis, on the `z` of its space, so a rotation and a velocity of that space turn a quarter turn around `x` on their way to Jolt.
    [[nodiscard]] static JPH::Quat toSwingTwistSpace(const math::Quat& value) noexcept;
    [[nodiscard]] static JPH::Vec3 toSwingTwistSpace(math::Vec3 value) noexcept;
    [[nodiscard]] static JPH::Ref<JPH::PathConstraintPath> makePath(const math::Spline3D& spline, const JPH::Body& first);

    [[nodiscard]] const Record& getRecord(JointId id) const;
    [[nodiscard]] Record& getRecord(JointId id);
    [[nodiscard]] JPH::Body& getBody(std::optional<BodyId> id) const;

    // Whether the joint is enabled and every body it holds is in the simulation.
    [[nodiscard]] bool isHolding(const Record& record) const;
    void wake(const Record& record) const;

    // The targets of three axes of a six degrees of freedom joint from the first, and their limits.
    [[nodiscard]] static JPH::Vec3 gatherTargets(const Record& record, std::size_t first, bool velocity) noexcept;
    [[nodiscard]] static float limitOf(const Joint3D::AxisSettings& settings, bool lower) noexcept;
    [[nodiscard]] static JPH::Vec3 gatherLimits(const Record& record, std::size_t first, bool lower) noexcept;

    [[nodiscard]] static bool hasLimits(Joint3D::Type type) noexcept;
    [[nodiscard]] static bool hasFriction(Joint3D::Type type) noexcept;
    [[nodiscard]] static float getLimit(const Record& record, bool lower);
    [[nodiscard]] static float getFriction(const Record& record);

    // Give the constraint a setting alone, without waking its bodies.
    static void applyLimits(const Record& record, float lower, float upper);
    static void applyFriction(const Record& record, float value);
    static void applyConeAngle(Record& record, float value);
    static void applyLimitSpring(const Record& record);
    static void applyAxisLimits(const Record& record);
    static void applyAxis(const Record& record, std::size_t index);

    [[nodiscard]] static Settings readSettings(const Record& record);
    static void applySettings(Record& record, const Settings& settings);

    // Puts the point of a side of the constraint where a state had it in the space of its body.
    static void placePoint(JPH::TwoBodyConstraint& constraint, const JPH::Body& body, JPH::Vec3Arg current, JPH::Vec3Arg wanted);

    // A spring of a frequency or a stiffness of 0 leaves its limit rigid.
    [[nodiscard]] static bool isRigid(const Joint3D::Spring& spring) noexcept;

    // The spring that softens a limit, or none for a rigid limit.
    [[nodiscard]] static std::optional<Joint3D::Spring> softOf(const Joint3D::Spring& spring) noexcept;

    [[nodiscard]] static MotorAim3D::Limits limitsOf(const Joint3D::AxisSettings& settings) noexcept;
    [[nodiscard]] static MotorAim3D::Limits limitsOf(const Record& record);
    [[nodiscard]] static Frame frameBetween(const JPH::TwoBodyConstraint& constraint);

    // Gives the motors of the constraint, by its type, what they drive at in the step that comes within the limits of the joint, from what the app set.
    static void aimMotors(const Record& record, float seconds);
    static void aimHinge(const Record& record, float seconds);
    static void aimSlider(const Record& record, float seconds);
    static void aimPath(const Record& record);
    static void aimSwingTwist(const Record& record, float seconds);
    static void aimSixDof(const Record& record, float seconds);

    // The state of a motor that drives at the speed, which is off while the motor lets go of a joint past a soft limit.
    [[nodiscard]] static JPH::EMotorState aimedState(const Joint3D::Motor& motor, const std::optional<float>& speed) noexcept;

    // Writes the rows of the joint, by its type.
    static void addRows(const Record& record, JointRows3D& reader);
    static void addHingeRows(const Record& record, JointRows3D& reader);
    static void addSliderRows(const Record& record, JointRows3D& reader);
    static void addSwingTwistRows(const Record& record, JointRows3D& reader);
    static void addSixDofRows(const Record& record, JointRows3D& reader);
    static void addSixDofMotorRows(const Record& record, const JPH::SixDOFConstraint& six, JointRows3D& reader);
    static void addPathRows(const Record& record, JointRows3D& reader);
    static void addGearRows(const Record& record, JointRows3D& reader);
    static void addRackRows(const Record& record, JointRows3D& reader);
    static void addPulleyRows(const Record& record, JointRows3D& reader);
    [[nodiscard]] static float swingOf(const Joint3D::AxisSettings& settings) noexcept;

    // Drives the row of the sides with the motor, at `velocity` or by `depth` through its spring, or, while it is off, holds it with the friction, as the world drives its motors.
    static void addMotorRow(JointRows3D& reader, const JointRows3D::Part& first, const JointRows3D::Part& second, const Joint3D::Motor& motor, float velocity, float depth, float friction);

    // How far the second frame turns around each axis of its own frame to reach the target rotation against the first, the short way round, keeping only the turns around the axes whose bits `axes` sets, as the world measures the turn that a motor of position closes.
    [[nodiscard]] static std::array<float, 3> turnsTo(const math::Quat& relative, const math::Quat& target, unsigned axes);

    // The rotation of the frame of a path at a point, in the space of the path.
    [[nodiscard]] static math::Quat frameOf(JPH::Vec3 tangent, JPH::Vec3 normal, JPH::Vec3 binormal);

    // The id of the joint in the slot.
    [[nodiscard]] JointId idOf(std::size_t index) const noexcept;
    [[nodiscard]] static std::size_t indexOf(JointId id) noexcept;

    // Gives the constraint the settings, the state and the targets of the motor in the slot.
    static void applyMotor(Record& record, Joint3D::MotorSlot slot);

    // Gives the constraint the forces and springs of every motor of the joint.
    static void tuneMotors(const Record& record);

    JPH::PhysicsSystem& system;
    ContactFilter3D& contacts;
    std::vector<Record> records;
    std::vector<std::size_t> freeSlots;
};

} // namespace haylen::physics3d::jolt
