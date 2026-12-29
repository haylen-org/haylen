// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `d15495186a3ec3c81894bf1a552326ed78f5f9513e92f5e9579dfc4a9e7989fe`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3DClient.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/ShapeChild3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3DClient.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.Simulation3D`, which calls the table of its provider. The simulation of one 3D world, which a backend makes, in meters and seconds. The world checks every value before it reaches the simulation and calls it on the thread that steps the world, so a simulation trusts its input and needs no lock of its own, except the queries, which the threads of a batch run side by side while nothing changes the simulation. A body, a joint and a soft body are handles that name them while they live and never name what comes after them. Every function that belongs to a capability is there exactly when the backend names the capability in `getCapabilities`.
class Simulation3DClient final {
  public:
    // How a body moves.
    enum class BodyType : std::uint32_t {
        Static,
        Kinematic,
        Dynamic,
    };

    // How a body moves through what lies on its way.
    enum class MotionQuality : std::uint32_t {
        Discrete,
        LinearCast,
    };

    // How the materials of two bodies combine into the material of their contact.
    enum class CombineRule : std::uint32_t {
        Average,
        Minimum,
        Multiply,
        Maximum,
    };

    // Who a body belongs to.
    enum class BodyOwner : std::uint32_t {
        World,
        Character,
        Vehicle,
        Articulation,
    };

    // A vector of a body.
    enum class BodyVector : std::uint32_t {
        LinearVelocity,
        AngularVelocity,
        CenterOfMass,
        Inertia,
        WorldCenter,
    };

    // A number of a body.
    enum class BodyValue : std::uint32_t {
        Mass,
        LinearDamping,
        AngularDamping,
        GravityScale,
        MaxLinearSpeed,
        MaxAngularSpeed,
        Friction,
        Restitution,
    };

    // A switch of a body.
    enum class BodyFlag : std::uint32_t {
        SleepEnabled,
        Awake,
        Sensor,
        CollideWithStatic,
        EnhancedInternalEdgeRemoval,
        Enabled,
    };

    // How a push moves a body.
    enum class PushKind : std::uint32_t {
        Force,
        Impulse,
        Torque,
        AngularImpulse,
    };

    // A part of the material of a body.
    enum class BodyMaterial : std::uint32_t {
        Friction,
        Restitution,
    };

    // What a joint holds.
    enum class JointType : std::uint32_t {
        Fixed,
        Point,
        Distance,
        Hinge,
        Slider,
        Cone,
        SwingTwist,
        SixDof,
        Path,
        Gear,
        RackAndPinion,
        Pulley,
    };

    // An axis of a six degrees joint.
    enum class JointAxis : std::uint32_t {
        X,
        Y,
        Z,
        RotationX,
        RotationY,
        RotationZ,
    };

    // How a six degrees joint holds an axis.
    enum class AxisMode : std::uint32_t {
        Free,
        Limited,
        Fixed,
    };

    // How a spring is given.
    enum class SpringMode : std::uint32_t {
        Frequency,
        Stiffness,
        Acceleration,
    };

    // What a motor drives.
    enum class MotorState : std::uint32_t {
        Off,
        Velocity,
        Position,
    };

    // How a body on a path turns.
    enum class PathRotation : std::uint32_t {
        Free,
        AroundTangent,
        AroundNormal,
        AroundBinormal,
        WithPath,
        Fixed,
    };

    // A number of a joint.
    enum class JointValue : std::uint32_t {
        Lower,
        Upper,
        Friction,
        HalfConeAngle,
        PlaneHalfConeAngle,
        Ratio,
        Angle,
        Position,
        Length,
        Fraction,
    };

    // A motor of a joint.
    enum class MotorSlot : std::uint32_t {
        Main,
        Swing,
        X,
        Y,
        Z,
        RotationX,
        RotationY,
        RotationZ,
    };

    // The kind of the curve of a path.
    enum class SplineKind : std::uint32_t {
        Linear,
        CatmullRom,
        QuadraticBezier,
        Bezier,
        BSpline,
        Nurbs,
    };

    // Which hit of a cast to return.
    enum class Collect : std::uint32_t {
        Closest,
        Any,
    };

    // A number of a soft body.
    enum class SoftBodyValue : std::uint32_t {
        Pressure,
        LinearDamping,
        MaxLinearSpeed,
        GravityScale,
        Friction,
        Restitution,
        VertexRadius,
        Volume,
    };

    // What a reading of the vertices of a soft body holds.
    enum class VertexData : std::uint32_t {
        Position,
        Velocity,
        Normal,
    };

    // The settings of a world, in meters and seconds.
    struct Settings {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_SETTINGS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Settings";

        haylen::math::Vec3 gravity{};
        std::int32_t collisionSteps{};
        std::int32_t velocitySteps{};
        std::int32_t positionSteps{};
        bool sleepEnabled{};
        float timeBeforeSleep{};
        float sleepVelocity{};
        float speculativeContactDistance{};
        float penetrationSlop{};
        float restitutionThreshold{};
        float hitThreshold{};
        std::int32_t maxBodies{};
        std::int32_t maxBodyPairs{};
        std::int32_t maxContactConstraints{};
        std::int32_t threads{};
        bool interpolate{};
        bool enhancedInternalEdgeRemoval{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DSettings toC(const Settings& value) noexcept {
            HaylenPhysics3DSimulation3DSettings result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.gravity = haylen::core::ContractValues::toC(value.gravity);
            result.collisionSteps = value.collisionSteps;
            result.velocitySteps = value.velocitySteps;
            result.positionSteps = value.positionSteps;
            result.sleepEnabled = value.sleepEnabled;
            result.timeBeforeSleep = value.timeBeforeSleep;
            result.sleepVelocity = value.sleepVelocity;
            result.speculativeContactDistance = value.speculativeContactDistance;
            result.penetrationSlop = value.penetrationSlop;
            result.restitutionThreshold = value.restitutionThreshold;
            result.hitThreshold = value.hitThreshold;
            result.maxBodies = value.maxBodies;
            result.maxBodyPairs = value.maxBodyPairs;
            result.maxContactConstraints = value.maxContactConstraints;
            result.threads = value.threads;
            result.interpolate = value.interpolate;
            result.enhancedInternalEdgeRemoval = value.enhancedInternalEdgeRemoval;
            return result;
        }
        [[nodiscard]] static Settings fromC(const HaylenPhysics3DSimulation3DSettings& value) noexcept {
            Settings result;
            result.gravity = haylen::core::ContractValues::fromC(value.gravity);
            result.collisionSteps = value.collisionSteps;
            result.velocitySteps = value.velocitySteps;
            result.positionSteps = value.positionSteps;
            result.sleepEnabled = value.sleepEnabled;
            result.timeBeforeSleep = value.timeBeforeSleep;
            result.sleepVelocity = value.sleepVelocity;
            result.speculativeContactDistance = value.speculativeContactDistance;
            result.penetrationSlop = value.penetrationSlop;
            result.restitutionThreshold = value.restitutionThreshold;
            result.hitThreshold = value.hitThreshold;
            result.maxBodies = value.maxBodies;
            result.maxBodyPairs = value.maxBodyPairs;
            result.maxContactConstraints = value.maxContactConstraints;
            result.threads = value.threads;
            result.interpolate = value.interpolate;
            result.enhancedInternalEdgeRemoval = value.enhancedInternalEdgeRemoval;
            result.next = value.header.next;
            return result;
        }
    };

    // What a world holds and what its last step cost.
    struct Stats {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_STATS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Stats";

        std::int32_t bodies{};
        std::int32_t softBodies{};
        std::int32_t activeBodies{};
        std::int32_t stepThreads{};
        float stepMilliseconds{};
        std::uint64_t temporaryMemory{};
        std::uint64_t temporaryMemoryPeak{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DStats toC(const Stats& value) noexcept {
            HaylenPhysics3DSimulation3DStats result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bodies = value.bodies;
            result.softBodies = value.softBodies;
            result.activeBodies = value.activeBodies;
            result.stepThreads = value.stepThreads;
            result.stepMilliseconds = value.stepMilliseconds;
            result.temporaryMemory = value.temporaryMemory;
            result.temporaryMemoryPeak = value.temporaryMemoryPeak;
            return result;
        }
        [[nodiscard]] static Stats fromC(const HaylenPhysics3DSimulation3DStats& value) noexcept {
            Stats result;
            result.bodies = value.bodies;
            result.softBodies = value.softBodies;
            result.activeBodies = value.activeBodies;
            result.stepThreads = value.stepThreads;
            result.stepMilliseconds = value.stepMilliseconds;
            result.temporaryMemory = value.temporaryMemory;
            result.temporaryMemoryPeak = value.temporaryMemoryPeak;
            result.next = value.header.next;
            return result;
        }
    };

    // The limits that a step ran into, whose contacts it left out.
    struct StepReport {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_STEP_REPORT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.StepReport";

        bool bodyPairsFull{};
        bool contactConstraintsFull{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DStepReport toC(const StepReport& value) noexcept {
            HaylenPhysics3DSimulation3DStepReport result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bodyPairsFull = value.bodyPairsFull;
            result.contactConstraintsFull = value.contactConstraintsFull;
            return result;
        }
        [[nodiscard]] static StepReport fromC(const HaylenPhysics3DSimulation3DStepReport& value) noexcept {
            StepReport result;
            result.bodyPairsFull = value.bodyPairsFull;
            result.contactConstraintsFull = value.contactConstraintsFull;
            result.next = value.header.next;
            return result;
        }
    };

    // The axes that a body cannot move or turn along.
    struct MotionLocks {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_MOTION_LOCKS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.MotionLocks";

        bool x{};
        bool y{};
        bool z{};
        bool rotationX{};
        bool rotationY{};
        bool rotationZ{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DMotionLocks toC(const MotionLocks& value) noexcept {
            HaylenPhysics3DSimulation3DMotionLocks result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.rotationX = value.rotationX;
            result.rotationY = value.rotationY;
            result.rotationZ = value.rotationZ;
            return result;
        }
        [[nodiscard]] static MotionLocks fromC(const HaylenPhysics3DSimulation3DMotionLocks& value) noexcept {
            MotionLocks result;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.rotationX = value.rotationX;
            result.rotationY = value.rotationY;
            result.rotationZ = value.rotationZ;
            result.next = value.header.next;
            return result;
        }
    };

    // The events that a body reports.
    struct Events {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_EVENTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Events";

        bool contact{};
        bool persist{};
        bool hit{};
        bool sensor{};
        bool sleep{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DEvents toC(const Events& value) noexcept {
            HaylenPhysics3DSimulation3DEvents result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.contact = value.contact;
            result.persist = value.persist;
            result.hit = value.hit;
            result.sensor = value.sensor;
            result.sleep = value.sleep;
            return result;
        }
        [[nodiscard]] static Events fromC(const HaylenPhysics3DSimulation3DEvents& value) noexcept {
            Events result;
            result.contact = value.contact;
            result.persist = value.persist;
            result.hit = value.hit;
            result.sensor = value.sensor;
            result.sleep = value.sleep;
            result.next = value.header.next;
            return result;
        }
    };

    // Which bodies collide.
    struct Filter {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_FILTER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Filter";

        std::uint32_t category{};
        std::uint32_t mask{};
        std::int32_t group{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DFilter toC(const Filter& value) noexcept {
            HaylenPhysics3DSimulation3DFilter result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.category = value.category;
            result.mask = value.mask;
            result.group = value.group;
            return result;
        }
        [[nodiscard]] static Filter fromC(const HaylenPhysics3DSimulation3DFilter& value) noexcept {
            Filter result;
            result.category = value.category;
            result.mask = value.mask;
            result.group = value.group;
            result.next = value.header.next;
            return result;
        }
    };

    // A new body, whose chain carries the structs that a backend of a plugin reads while it makes the body, such as the material of a solver of its own, which a backend that does not know a struct marked as required refuses with `unsupported`.
    struct BodyOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_BODY_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.BodyOptions";

        Simulation3DClient::BodyType type{};
        Shape3DClient shape{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        haylen::math::Vec3 linearVelocity{};
        haylen::math::Vec3 angularVelocity{};
        Simulation3DClient::MotionQuality motionQuality{};
        Simulation3DClient::MotionLocks locks{};
        bool hasMass{};
        float mass{};
        bool hasInertia{};
        haylen::math::Vec3 inertia{};
        bool hasCenterOfMass{};
        haylen::math::Vec3 centerOfMass{};
        float linearDamping{};
        float angularDamping{};
        float gravityScale{};
        float maxLinearSpeed{};
        float maxAngularSpeed{};
        float friction{};
        float restitution{};
        Simulation3DClient::CombineRule frictionCombine{};
        Simulation3DClient::CombineRule restitutionCombine{};
        bool sleepEnabled{};
        bool sensor{};
        bool collideWithStatic{};
        bool enhancedInternalEdgeRemoval{};
        bool enabled{};
        Simulation3DClient::Filter filter{};
        Simulation3DClient::Events events{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DBodyOptions toC(const BodyOptions& value) noexcept {
            HaylenPhysics3DSimulation3DBodyOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.shape = value.shape.getObject();
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.linearVelocity = haylen::core::ContractValues::toC(value.linearVelocity);
            result.angularVelocity = haylen::core::ContractValues::toC(value.angularVelocity);
            result.motionQuality = static_cast<std::uint32_t>(value.motionQuality);
            result.locks = Simulation3DClient::MotionLocks::toC(value.locks);
            result.hasMass = value.hasMass;
            result.mass = value.mass;
            result.hasInertia = value.hasInertia;
            result.inertia = haylen::core::ContractValues::toC(value.inertia);
            result.hasCenterOfMass = value.hasCenterOfMass;
            result.centerOfMass = haylen::core::ContractValues::toC(value.centerOfMass);
            result.linearDamping = value.linearDamping;
            result.angularDamping = value.angularDamping;
            result.gravityScale = value.gravityScale;
            result.maxLinearSpeed = value.maxLinearSpeed;
            result.maxAngularSpeed = value.maxAngularSpeed;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.frictionCombine = static_cast<std::uint32_t>(value.frictionCombine);
            result.restitutionCombine = static_cast<std::uint32_t>(value.restitutionCombine);
            result.sleepEnabled = value.sleepEnabled;
            result.sensor = value.sensor;
            result.collideWithStatic = value.collideWithStatic;
            result.enhancedInternalEdgeRemoval = value.enhancedInternalEdgeRemoval;
            result.enabled = value.enabled;
            result.filter = Simulation3DClient::Filter::toC(value.filter);
            result.events = Simulation3DClient::Events::toC(value.events);
            return result;
        }
        [[nodiscard]] static BodyOptions fromC(const HaylenPhysics3DSimulation3DBodyOptions& value) noexcept {
            BodyOptions result;
            result.type = static_cast<Simulation3DClient::BodyType>(value.type);
            result.shape = Shape3DClient(value.shape);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.linearVelocity = haylen::core::ContractValues::fromC(value.linearVelocity);
            result.angularVelocity = haylen::core::ContractValues::fromC(value.angularVelocity);
            result.motionQuality = static_cast<Simulation3DClient::MotionQuality>(value.motionQuality);
            result.locks = Simulation3DClient::MotionLocks::fromC(value.locks);
            result.hasMass = value.hasMass;
            result.mass = value.mass;
            result.hasInertia = value.hasInertia;
            result.inertia = haylen::core::ContractValues::fromC(value.inertia);
            result.hasCenterOfMass = value.hasCenterOfMass;
            result.centerOfMass = haylen::core::ContractValues::fromC(value.centerOfMass);
            result.linearDamping = value.linearDamping;
            result.angularDamping = value.angularDamping;
            result.gravityScale = value.gravityScale;
            result.maxLinearSpeed = value.maxLinearSpeed;
            result.maxAngularSpeed = value.maxAngularSpeed;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.frictionCombine = static_cast<Simulation3DClient::CombineRule>(value.frictionCombine);
            result.restitutionCombine = static_cast<Simulation3DClient::CombineRule>(value.restitutionCombine);
            result.sleepEnabled = value.sleepEnabled;
            result.sensor = value.sensor;
            result.collideWithStatic = value.collideWithStatic;
            result.enhancedInternalEdgeRemoval = value.enhancedInternalEdgeRemoval;
            result.enabled = value.enabled;
            result.filter = Simulation3DClient::Filter::fromC(value.filter);
            result.events = Simulation3DClient::Events::fromC(value.events);
            result.next = value.header.next;
            return result;
        }
    };

    // A surface of water that floats a body for the next step.
    struct Water {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_WATER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Water";

        haylen::math::Vec3 surface{};
        haylen::math::Vec3 normal{};
        float buoyancy{};
        float linearDrag{};
        float angularDrag{};
        haylen::math::Vec3 flow{};
        haylen::math::Vec3 gravity{};
        float deltaSeconds{};
        bool wake{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DWater toC(const Water& value) noexcept {
            HaylenPhysics3DSimulation3DWater result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.surface = haylen::core::ContractValues::toC(value.surface);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.buoyancy = value.buoyancy;
            result.linearDrag = value.linearDrag;
            result.angularDrag = value.angularDrag;
            result.flow = haylen::core::ContractValues::toC(value.flow);
            result.gravity = haylen::core::ContractValues::toC(value.gravity);
            result.deltaSeconds = value.deltaSeconds;
            result.wake = value.wake;
            return result;
        }
        [[nodiscard]] static Water fromC(const HaylenPhysics3DSimulation3DWater& value) noexcept {
            Water result;
            result.surface = haylen::core::ContractValues::fromC(value.surface);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.buoyancy = value.buoyancy;
            result.linearDrag = value.linearDrag;
            result.angularDrag = value.angularDrag;
            result.flow = haylen::core::ContractValues::fromC(value.flow);
            result.gravity = haylen::core::ContractValues::fromC(value.gravity);
            result.deltaSeconds = value.deltaSeconds;
            result.wake = value.wake;
            result.next = value.header.next;
            return result;
        }
    };

    // A push of a body.
    struct Push {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_PUSH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Push";

        Simulation3DClient::PushKind kind{};
        haylen::math::Vec3 value{};
        bool hasPoint{};
        haylen::math::Vec3 point{};
        bool wake{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DPush toC(const Push& value) noexcept {
            HaylenPhysics3DSimulation3DPush result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.value = haylen::core::ContractValues::toC(value.value);
            result.hasPoint = value.hasPoint;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.wake = value.wake;
            return result;
        }
        [[nodiscard]] static Push fromC(const HaylenPhysics3DSimulation3DPush& value) noexcept {
            Push result;
            result.kind = static_cast<Simulation3DClient::PushKind>(value.kind);
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.hasPoint = value.hasPoint;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.wake = value.wake;
            result.next = value.header.next;
            return result;
        }
    };

    // The part of the shape of a body that a new shape changes.
    struct ShapeChange {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_SHAPE_CHANGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.ShapeChange";

        bool hasBox{};
        haylen::math::Box3D box{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DShapeChange toC(const ShapeChange& value) noexcept {
            HaylenPhysics3DSimulation3DShapeChange result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hasBox = value.hasBox;
            result.box = haylen::core::ContractValues::toC(value.box);
            return result;
        }
        [[nodiscard]] static ShapeChange fromC(const HaylenPhysics3DSimulation3DShapeChange& value) noexcept {
            ShapeChange result;
            result.hasBox = value.hasBox;
            result.box = haylen::core::ContractValues::fromC(value.box);
            result.next = value.header.next;
            return result;
        }
    };

    // A force and a torque about the center of mass of a body.
    struct Forces {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_FORCES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Forces";

        haylen::math::Vec3 force{};
        haylen::math::Vec3 torque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DForces toC(const Forces& value) noexcept {
            HaylenPhysics3DSimulation3DForces result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.force = haylen::core::ContractValues::toC(value.force);
            result.torque = haylen::core::ContractValues::toC(value.torque);
            return result;
        }
        [[nodiscard]] static Forces fromC(const HaylenPhysics3DSimulation3DForces& value) noexcept {
            Forces result;
            result.force = haylen::core::ContractValues::fromC(value.force);
            result.torque = haylen::core::ContractValues::fromC(value.torque);
            result.next = value.header.next;
            return result;
        }
    };

    // A spring.
    struct Spring {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_SPRING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Spring";

        Simulation3DClient::SpringMode mode{};
        float frequency{};
        float stiffness{};
        float damping{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DSpring toC(const Spring& value) noexcept {
            HaylenPhysics3DSimulation3DSpring result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.frequency = value.frequency;
            result.stiffness = value.stiffness;
            result.damping = value.damping;
            return result;
        }
        [[nodiscard]] static Spring fromC(const HaylenPhysics3DSimulation3DSpring& value) noexcept {
            Spring result;
            result.mode = static_cast<Simulation3DClient::SpringMode>(value.mode);
            result.frequency = value.frequency;
            result.stiffness = value.stiffness;
            result.damping = value.damping;
            result.next = value.header.next;
            return result;
        }
    };

    // A motor of a joint.
    struct Motor {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Motor";

        Simulation3DClient::MotorState state{};
        float targetVelocity{};
        float targetPosition{};
        float maxForce{};
        float maxTorque{};
        Simulation3DClient::Spring spring{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DMotor toC(const Motor& value) noexcept {
            HaylenPhysics3DSimulation3DMotor result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.targetVelocity = value.targetVelocity;
            result.targetPosition = value.targetPosition;
            result.maxForce = value.maxForce;
            result.maxTorque = value.maxTorque;
            result.spring = Simulation3DClient::Spring::toC(value.spring);
            return result;
        }
        [[nodiscard]] static Motor fromC(const HaylenPhysics3DSimulation3DMotor& value) noexcept {
            Motor result;
            result.state = static_cast<Simulation3DClient::MotorState>(value.state);
            result.targetVelocity = value.targetVelocity;
            result.targetPosition = value.targetPosition;
            result.maxForce = value.maxForce;
            result.maxTorque = value.maxTorque;
            result.spring = Simulation3DClient::Spring::fromC(value.spring);
            result.next = value.header.next;
            return result;
        }
    };

    // How a six degrees joint holds an axis.
    struct AxisSettings {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_AXIS_SETTINGS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.AxisSettings";

        Simulation3DClient::AxisMode mode{};
        float lower{};
        float upper{};
        Simulation3DClient::Spring limitSpring{};
        float friction{};
        Simulation3DClient::Motor motor{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DAxisSettings toC(const AxisSettings& value) noexcept {
            HaylenPhysics3DSimulation3DAxisSettings result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.lower = value.lower;
            result.upper = value.upper;
            result.limitSpring = Simulation3DClient::Spring::toC(value.limitSpring);
            result.friction = value.friction;
            result.motor = Simulation3DClient::Motor::toC(value.motor);
            return result;
        }
        [[nodiscard]] static AxisSettings fromC(const HaylenPhysics3DSimulation3DAxisSettings& value) noexcept {
            AxisSettings result;
            result.mode = static_cast<Simulation3DClient::AxisMode>(value.mode);
            result.lower = value.lower;
            result.upper = value.upper;
            result.limitSpring = Simulation3DClient::Spring::fromC(value.limitSpring);
            result.friction = value.friction;
            result.motor = Simulation3DClient::Motor::fromC(value.motor);
            result.next = value.header.next;
            return result;
        }
    };

    // The load that held a joint in the last step.
    struct Load {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_LOAD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Load";

        float force{};
        float torque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DLoad toC(const Load& value) noexcept {
            HaylenPhysics3DSimulation3DLoad result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.force = value.force;
            result.torque = value.torque;
            return result;
        }
        [[nodiscard]] static Load fromC(const HaylenPhysics3DSimulation3DLoad& value) noexcept {
            Load result;
            result.force = value.force;
            result.torque = value.torque;
            result.next = value.header.next;
            return result;
        }
    };

    // The curve of a path.
    struct Spline {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_SPLINE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Spline";

        Simulation3DClient::SplineKind kind{};
        std::span<const HaylenVec3> points{};
        bool closed{};
        float alpha{};
        float tension{};
        std::int32_t degree{};
        std::span<const float> weights{};
        std::span<const float> knots{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DSpline toC(const Spline& value) noexcept {
            HaylenPhysics3DSimulation3DSpline result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.closed = value.closed;
            result.alpha = value.alpha;
            result.tension = value.tension;
            result.degree = value.degree;
            result.weights = value.weights.data();
            result.weightsCount = value.weights.size();
            result.knots = value.knots.data();
            result.knotsCount = value.knots.size();
            return result;
        }
        [[nodiscard]] static Spline fromC(const HaylenPhysics3DSimulation3DSpline& value) noexcept {
            Spline result;
            result.kind = static_cast<Simulation3DClient::SplineKind>(value.kind);
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(value.points, value.pointsCount);
            result.closed = value.closed;
            result.alpha = value.alpha;
            result.tension = value.tension;
            result.degree = value.degree;
            result.weights = value.weightsCount == 0 ? std::span<const float>() : std::span<const float>(value.weights, value.weightsCount);
            result.knots = value.knotsCount == 0 ? std::span<const float>() : std::span<const float>(value.knots, value.knotsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A new joint, between the first body and the second one or the world.
    struct JointOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.JointOptions";

        Simulation3DClient::JointType type{};
        HaylenHandle first{};
        HaylenHandle second{};
        haylen::math::Vec3 point{};
        bool hasSecondPoint{};
        haylen::math::Vec3 secondPoint{};
        haylen::math::Vec3 axis{};
        haylen::math::Vec3 normal{};
        haylen::math::Vec3 secondAxis{};
        bool hasLower{};
        float lower{};
        bool hasUpper{};
        float upper{};
        Simulation3DClient::Spring limitSpring{};
        float friction{};
        float halfConeAngle{};
        float planeHalfConeAngle{};
        Simulation3DClient::Motor motor{};
        Simulation3DClient::Motor swingMotor{};
        haylen::math::Quat targetRotation{};
        haylen::math::Vec3 targetAngularVelocity{};
        std::span<const HaylenPhysics3DSimulation3DAxisSettings> axes{};
        bool hasPath{};
        Simulation3DClient::Spline path{};
        Simulation3DClient::PathRotation pathRotation{};
        float pathFraction{};
        float ratio{};
        HaylenHandle firstJoint{};
        HaylenHandle secondJoint{};
        haylen::math::Vec3 fixedPoint{};
        haylen::math::Vec3 secondFixedPoint{};
        std::int32_t priority{};
        std::int32_t velocitySteps{};
        std::int32_t positionSteps{};
        bool collideConnected{};
        bool enabled{};
        bool hasBreakForce{};
        float breakForce{};
        bool hasBreakTorque{};
        float breakTorque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DJointOptions toC(const JointOptions& value) noexcept {
            HaylenPhysics3DSimulation3DJointOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.first = value.first;
            result.second = value.second;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.hasSecondPoint = value.hasSecondPoint;
            result.secondPoint = haylen::core::ContractValues::toC(value.secondPoint);
            result.axis = haylen::core::ContractValues::toC(value.axis);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.secondAxis = haylen::core::ContractValues::toC(value.secondAxis);
            result.hasLower = value.hasLower;
            result.lower = value.lower;
            result.hasUpper = value.hasUpper;
            result.upper = value.upper;
            result.limitSpring = Simulation3DClient::Spring::toC(value.limitSpring);
            result.friction = value.friction;
            result.halfConeAngle = value.halfConeAngle;
            result.planeHalfConeAngle = value.planeHalfConeAngle;
            result.motor = Simulation3DClient::Motor::toC(value.motor);
            result.swingMotor = Simulation3DClient::Motor::toC(value.swingMotor);
            result.targetRotation = haylen::core::ContractValues::toC(value.targetRotation);
            result.targetAngularVelocity = haylen::core::ContractValues::toC(value.targetAngularVelocity);
            result.axes = value.axes.data();
            result.axesCount = value.axes.size();
            result.hasPath = value.hasPath;
            result.path = Simulation3DClient::Spline::toC(value.path);
            result.pathRotation = static_cast<std::uint32_t>(value.pathRotation);
            result.pathFraction = value.pathFraction;
            result.ratio = value.ratio;
            result.firstJoint = value.firstJoint;
            result.secondJoint = value.secondJoint;
            result.fixedPoint = haylen::core::ContractValues::toC(value.fixedPoint);
            result.secondFixedPoint = haylen::core::ContractValues::toC(value.secondFixedPoint);
            result.priority = value.priority;
            result.velocitySteps = value.velocitySteps;
            result.positionSteps = value.positionSteps;
            result.collideConnected = value.collideConnected;
            result.enabled = value.enabled;
            result.hasBreakForce = value.hasBreakForce;
            result.breakForce = value.breakForce;
            result.hasBreakTorque = value.hasBreakTorque;
            result.breakTorque = value.breakTorque;
            return result;
        }
        [[nodiscard]] static JointOptions fromC(const HaylenPhysics3DSimulation3DJointOptions& value) noexcept {
            JointOptions result;
            result.type = static_cast<Simulation3DClient::JointType>(value.type);
            result.first = value.first;
            result.second = value.second;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.hasSecondPoint = value.hasSecondPoint;
            result.secondPoint = haylen::core::ContractValues::fromC(value.secondPoint);
            result.axis = haylen::core::ContractValues::fromC(value.axis);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.secondAxis = haylen::core::ContractValues::fromC(value.secondAxis);
            result.hasLower = value.hasLower;
            result.lower = value.lower;
            result.hasUpper = value.hasUpper;
            result.upper = value.upper;
            result.limitSpring = Simulation3DClient::Spring::fromC(value.limitSpring);
            result.friction = value.friction;
            result.halfConeAngle = value.halfConeAngle;
            result.planeHalfConeAngle = value.planeHalfConeAngle;
            result.motor = Simulation3DClient::Motor::fromC(value.motor);
            result.swingMotor = Simulation3DClient::Motor::fromC(value.swingMotor);
            result.targetRotation = haylen::core::ContractValues::fromC(value.targetRotation);
            result.targetAngularVelocity = haylen::core::ContractValues::fromC(value.targetAngularVelocity);
            result.axes = value.axesCount == 0 ? std::span<const HaylenPhysics3DSimulation3DAxisSettings>() : std::span<const HaylenPhysics3DSimulation3DAxisSettings>(value.axes, value.axesCount);
            result.hasPath = value.hasPath;
            result.path = Simulation3DClient::Spline::fromC(value.path);
            result.pathRotation = static_cast<Simulation3DClient::PathRotation>(value.pathRotation);
            result.pathFraction = value.pathFraction;
            result.ratio = value.ratio;
            result.firstJoint = value.firstJoint;
            result.secondJoint = value.secondJoint;
            result.fixedPoint = haylen::core::ContractValues::fromC(value.fixedPoint);
            result.secondFixedPoint = haylen::core::ContractValues::fromC(value.secondFixedPoint);
            result.priority = value.priority;
            result.velocitySteps = value.velocitySteps;
            result.positionSteps = value.positionSteps;
            result.collideConnected = value.collideConnected;
            result.enabled = value.enabled;
            result.hasBreakForce = value.hasBreakForce;
            result.breakForce = value.breakForce;
            result.hasBreakTorque = value.hasBreakTorque;
            result.breakTorque = value.breakTorque;
            result.next = value.header.next;
            return result;
        }
    };

    // A degree that a joint holds a body at, in the world, for the solve of an articulation that the body carries.
    struct JointRow {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_ROW_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.JointRow";

        HaylenHandle joint{};
        HaylenHandle other{};
        bool turn{};
        bool otherTurn{};
        haylen::math::Vec3 point{};
        haylen::math::Vec3 otherPoint{};
        haylen::math::Vec3 direction{};
        haylen::math::Vec3 otherDirection{};
        float depth{};
        float velocity{};
        float lower{};
        float upper{};
        bool hasSpring{};
        Simulation3DClient::Spring spring{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DJointRow toC(const JointRow& value) noexcept {
            HaylenPhysics3DSimulation3DJointRow result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.joint = value.joint;
            result.other = value.other;
            result.turn = value.turn;
            result.otherTurn = value.otherTurn;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.otherPoint = haylen::core::ContractValues::toC(value.otherPoint);
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.otherDirection = haylen::core::ContractValues::toC(value.otherDirection);
            result.depth = value.depth;
            result.velocity = value.velocity;
            result.lower = value.lower;
            result.upper = value.upper;
            result.hasSpring = value.hasSpring;
            result.spring = Simulation3DClient::Spring::toC(value.spring);
            return result;
        }
        [[nodiscard]] static JointRow fromC(const HaylenPhysics3DSimulation3DJointRow& value) noexcept {
            JointRow result;
            result.joint = value.joint;
            result.other = value.other;
            result.turn = value.turn;
            result.otherTurn = value.otherTurn;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.otherPoint = haylen::core::ContractValues::fromC(value.otherPoint);
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.otherDirection = haylen::core::ContractValues::fromC(value.otherDirection);
            result.depth = value.depth;
            result.velocity = value.velocity;
            result.lower = value.lower;
            result.upper = value.upper;
            result.hasSpring = value.hasSpring;
            result.spring = Simulation3DClient::Spring::fromC(value.spring);
            result.next = value.header.next;
            return result;
        }
    };

    // The bodies of a joint.
    struct JointBodies {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_BODIES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.JointBodies";

        HaylenHandle first{};
        HaylenHandle second{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DJointBodies toC(const JointBodies& value) noexcept {
            HaylenPhysics3DSimulation3DJointBodies result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.first = value.first;
            result.second = value.second;
            return result;
        }
        [[nodiscard]] static JointBodies fromC(const HaylenPhysics3DSimulation3DJointBodies& value) noexcept {
            JointBodies result;
            result.first = value.first;
            result.second = value.second;
            result.next = value.header.next;
            return result;
        }
    };

    // A body.
    struct BodyEntry {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_BODY_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.BodyEntry";

        HaylenHandle body{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DBodyEntry toC(const BodyEntry& value) noexcept {
            HaylenPhysics3DSimulation3DBodyEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.body = value.body;
            return result;
        }
        [[nodiscard]] static BodyEntry fromC(const HaylenPhysics3DSimulation3DBodyEntry& value) noexcept {
            BodyEntry result;
            result.body = value.body;
            result.next = value.header.next;
            return result;
        }
    };

    // A joint.
    struct JointEntry {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.JointEntry";

        HaylenHandle joint{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DJointEntry toC(const JointEntry& value) noexcept {
            HaylenPhysics3DSimulation3DJointEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.joint = value.joint;
            return result;
        }
        [[nodiscard]] static JointEntry fromC(const HaylenPhysics3DSimulation3DJointEntry& value) noexcept {
            JointEntry result;
            result.joint = value.joint;
            result.next = value.header.next;
            return result;
        }
    };

    // A soft body.
    struct SoftBodyEntry {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.SoftBodyEntry";

        HaylenHandle softBody{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DSoftBodyEntry toC(const SoftBodyEntry& value) noexcept {
            HaylenPhysics3DSimulation3DSoftBodyEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.softBody = value.softBody;
            return result;
        }
        [[nodiscard]] static SoftBodyEntry fromC(const HaylenPhysics3DSimulation3DSoftBodyEntry& value) noexcept {
            SoftBodyEntry result;
            result.softBody = value.softBody;
            result.next = value.header.next;
            return result;
        }
    };

    // A ray of a finite length.
    struct Ray {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_RAY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Ray";

        haylen::math::Vec3 origin{};
        haylen::math::Vec3 direction{};
        float length{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DRay toC(const Ray& value) noexcept {
            HaylenPhysics3DSimulation3DRay result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.origin = haylen::core::ContractValues::toC(value.origin);
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.length = value.length;
            return result;
        }
        [[nodiscard]] static Ray fromC(const HaylenPhysics3DSimulation3DRay& value) noexcept {
            Ray result;
            result.origin = haylen::core::ContractValues::fromC(value.origin);
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.length = value.length;
            result.next = value.header.next;
            return result;
        }
    };

    // A sphere.
    struct Sphere {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_SPHERE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Sphere";

        haylen::math::Vec3 center{};
        float radius{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DSphere toC(const Sphere& value) noexcept {
            HaylenPhysics3DSimulation3DSphere result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.center = haylen::core::ContractValues::toC(value.center);
            result.radius = value.radius;
            return result;
        }
        [[nodiscard]] static Sphere fromC(const HaylenPhysics3DSimulation3DSphere& value) noexcept {
            Sphere result;
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.radius = value.radius;
            result.next = value.header.next;
            return result;
        }
    };

    // The filter of a query.
    struct QueryFilter {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.QueryFilter";

        std::uint32_t mask{};
        bool sensors{};
        std::span<const HaylenHandle> ignored{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DQueryFilter toC(const QueryFilter& value) noexcept {
            HaylenPhysics3DSimulation3DQueryFilter result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mask = value.mask;
            result.sensors = value.sensors;
            result.ignored = value.ignored.data();
            result.ignoredCount = value.ignored.size();
            return result;
        }
        [[nodiscard]] static QueryFilter fromC(const HaylenPhysics3DSimulation3DQueryFilter& value) noexcept {
            QueryFilter result;
            result.mask = value.mask;
            result.sensors = value.sensors;
            result.ignored = value.ignoredCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.ignored, value.ignoredCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A hit of a query, where a cast fills the fraction along its length and an overlap fills the depth.
    struct Hit {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Hit";

        bool found{};
        HaylenHandle body{};
        haylen::math::Vec3 point{};
        haylen::math::Vec3 normal{};
        float fraction{};
        float depth{};
        bool hasChild{};
        std::uint32_t child{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DHit toC(const Hit& value) noexcept {
            HaylenPhysics3DSimulation3DHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.body = value.body;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.fraction = value.fraction;
            result.depth = value.depth;
            result.hasChild = value.hasChild;
            result.child = value.child;
            return result;
        }
        [[nodiscard]] static Hit fromC(const HaylenPhysics3DSimulation3DHit& value) noexcept {
            Hit result;
            result.found = value.found;
            result.body = value.body;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.fraction = value.fraction;
            result.depth = value.depth;
            result.hasChild = value.hasChild;
            result.child = value.child;
            result.next = value.header.next;
            return result;
        }
    };

    // A shape that moves through the world.
    struct ShapeCast {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_SHAPE_CAST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.ShapeCast";

        Shape3DClient shape{};
        BodyTransform3D start{};
        haylen::math::Vec3 motion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DShapeCast toC(const ShapeCast& value) noexcept {
            HaylenPhysics3DSimulation3DShapeCast result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape.getObject();
            result.start = BodyTransform3D::toC(value.start);
            result.motion = haylen::core::ContractValues::toC(value.motion);
            return result;
        }
        [[nodiscard]] static ShapeCast fromC(const HaylenPhysics3DSimulation3DShapeCast& value) noexcept {
            ShapeCast result;
            result.shape = Shape3DClient(value.shape);
            result.start = BodyTransform3D::fromC(value.start);
            result.motion = haylen::core::ContractValues::fromC(value.motion);
            result.next = value.header.next;
            return result;
        }
    };

    // A shape where it stands.
    struct PlacedShape {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_PLACED_SHAPE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.PlacedShape";

        Shape3DClient shape{};
        BodyTransform3D transform{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DPlacedShape toC(const PlacedShape& value) noexcept {
            HaylenPhysics3DSimulation3DPlacedShape result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape.getObject();
            result.transform = BodyTransform3D::toC(value.transform);
            return result;
        }
        [[nodiscard]] static PlacedShape fromC(const HaylenPhysics3DSimulation3DPlacedShape& value) noexcept {
            PlacedShape result;
            result.shape = Shape3DClient(value.shape);
            result.transform = BodyTransform3D::fromC(value.transform);
            result.next = value.header.next;
            return result;
        }
    };

    // The air that drags the faces of a soft body for the next step.
    struct Air {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_AIR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Air";

        haylen::math::Vec3 velocity{};
        float drag{};
        bool acceleration{};
        float deltaSeconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DAir toC(const Air& value) noexcept {
            HaylenPhysics3DSimulation3DAir result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            result.drag = value.drag;
            result.acceleration = value.acceleration;
            result.deltaSeconds = value.deltaSeconds;
            return result;
        }
        [[nodiscard]] static Air fromC(const HaylenPhysics3DSimulation3DAir& value) noexcept {
            Air result;
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.drag = value.drag;
            result.acceleration = value.acceleration;
            result.deltaSeconds = value.deltaSeconds;
            result.next = value.header.next;
            return result;
        }
    };

    // The joints that skin a soft body.
    struct Skin {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_SKIN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.Skin";

        std::span<const HaylenMat4> matrices{};
        bool hard{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DSkin toC(const Skin& value) noexcept {
            HaylenPhysics3DSimulation3DSkin result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.matrices = value.matrices.data();
            result.matricesCount = value.matrices.size();
            result.hard = value.hard;
            return result;
        }
        [[nodiscard]] static Skin fromC(const HaylenPhysics3DSimulation3DSkin& value) noexcept {
            Skin result;
            result.matrices = value.matricesCount == 0 ? std::span<const HaylenMat4>() : std::span<const HaylenMat4>(value.matrices, value.matricesCount);
            result.hard = value.hard;
            result.next = value.header.next;
            return result;
        }
    };

    // A new soft body.
    struct SoftBodyOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Simulation3D.SoftBodyOptions";

        SoftBodyShape3DClient shape{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        std::int32_t iterations{};
        float pressure{};
        float linearDamping{};
        float maxLinearSpeed{};
        float gravityScale{};
        float friction{};
        float restitution{};
        float vertexRadius{};
        bool sleepEnabled{};
        bool doubleSided{};
        Simulation3DClient::Filter filter{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DSimulation3DSoftBodyOptions toC(const SoftBodyOptions& value) noexcept {
            HaylenPhysics3DSimulation3DSoftBodyOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape.getObject();
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.iterations = value.iterations;
            result.pressure = value.pressure;
            result.linearDamping = value.linearDamping;
            result.maxLinearSpeed = value.maxLinearSpeed;
            result.gravityScale = value.gravityScale;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.vertexRadius = value.vertexRadius;
            result.sleepEnabled = value.sleepEnabled;
            result.doubleSided = value.doubleSided;
            result.filter = Simulation3DClient::Filter::toC(value.filter);
            return result;
        }
        [[nodiscard]] static SoftBodyOptions fromC(const HaylenPhysics3DSimulation3DSoftBodyOptions& value) noexcept {
            SoftBodyOptions result;
            result.shape = SoftBodyShape3DClient(value.shape);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.iterations = value.iterations;
            result.pressure = value.pressure;
            result.linearDamping = value.linearDamping;
            result.maxLinearSpeed = value.maxLinearSpeed;
            result.gravityScale = value.gravityScale;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.vertexRadius = value.vertexRadius;
            result.sleepEnabled = value.sleepEnabled;
            result.doubleSided = value.doubleSided;
            result.filter = Simulation3DClient::Filter::fromC(value.filter);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Simulation3D";

    Simulation3DClient() = default;
    explicit Simulation3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DSimulation3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->step == nullptr) {
            return "the function \"step\"";
        }
        if (table->readEvents == nullptr) {
            return "the function \"readEvents\"";
        }
        if (table->configure == nullptr) {
            return "the function \"configure\"";
        }
        if (table->getStats == nullptr) {
            return "the function \"getStats\"";
        }
        if (table->addBody == nullptr) {
            return "the function \"addBody\"";
        }
        if (table->destroyBody == nullptr) {
            return "the function \"destroyBody\"";
        }
        if (table->isBodyValid == nullptr) {
            return "the function \"isBodyValid\"";
        }
        if (table->getBodyOwner == nullptr) {
            return "the function \"getBodyOwner\"";
        }
        if (table->setBodyOwner == nullptr) {
            return "the function \"setBodyOwner\"";
        }
        if (table->getBodySlot == nullptr) {
            return "the function \"getBodySlot\"";
        }
        if (table->getBodyType == nullptr) {
            return "the function \"getBodyType\"";
        }
        if (table->setBodyType == nullptr) {
            return "the function \"setBodyType\"";
        }
        if (table->getBodyTransform == nullptr) {
            return "the function \"getBodyTransform\"";
        }
        if (table->setBodyTransform == nullptr) {
            return "the function \"setBodyTransform\"";
        }
        if (table->moveBody == nullptr) {
            return "the function \"moveBody\"";
        }
        if (table->readBodyTransforms == nullptr) {
            return "the function \"readBodyTransforms\"";
        }
        if (table->writeBodyTransforms == nullptr) {
            return "the function \"writeBodyTransforms\"";
        }
        if (table->getBodyVector == nullptr) {
            return "the function \"getBodyVector\"";
        }
        if (table->setBodyVector == nullptr) {
            return "the function \"setBodyVector\"";
        }
        if (table->getBodyValue == nullptr) {
            return "the function \"getBodyValue\"";
        }
        if (table->setBodyValue == nullptr) {
            return "the function \"setBodyValue\"";
        }
        if (table->hasBodyFlag == nullptr) {
            return "the function \"hasBodyFlag\"";
        }
        if (table->enableBodyFlag == nullptr) {
            return "the function \"enableBodyFlag\"";
        }
        if (table->disableBodyFlag == nullptr) {
            return "the function \"disableBodyFlag\"";
        }
        if (table->resetMass == nullptr) {
            return "the function \"resetMass\"";
        }
        if (table->pushBody == nullptr) {
            return "the function \"pushBody\"";
        }
        if (table->getBodyBounds == nullptr) {
            return "the function \"getBodyBounds\"";
        }
        if (table->getBodyEvents == nullptr) {
            return "the function \"getBodyEvents\"";
        }
        if (table->setBodyEvents == nullptr) {
            return "the function \"setBodyEvents\"";
        }
        if (table->getBodyFilter == nullptr) {
            return "the function \"getBodyFilter\"";
        }
        if (table->setBodyFilter == nullptr) {
            return "the function \"setBodyFilter\"";
        }
        if (table->getBodyShape == nullptr) {
            return "the function \"getBodyShape\"";
        }
        if (table->setBodyShape == nullptr) {
            return "the function \"setBodyShape\"";
        }
        if (table->collectActiveBodies == nullptr) {
            return "the function \"collectActiveBodies\"";
        }
        if (table->collectBodies == nullptr) {
            return "the function \"collectBodies\"";
        }
        if (table->getBounds == nullptr) {
            return "the function \"getBounds\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    // What a backend without a capability lacks, as the end of a sentence about the backend.
    static constexpr std::string_view kWithoutJoints = "simulates no joints";
    static constexpr std::string_view kWithoutJointDrives = "drives no rotation of a joint";
    static constexpr std::string_view kWithoutArticulations = "carries no articulations";
    static constexpr std::string_view kWithoutIgnoredPairs = "lets no pair of bodies pass through each other";
    static constexpr std::string_view kWithoutRayQueries = "casts no rays";
    static constexpr std::string_view kWithoutShapeQueries = "casts and overlaps no shapes";
    static constexpr std::string_view kWithoutContactFilter = "lets no listener take part in its contacts";
    static constexpr std::string_view kWithoutCharacters = "moves no characters";
    static constexpr std::string_view kWithoutRigidCharacters = "moves no rigid characters";
    static constexpr std::string_view kWithoutWheeledVehicles = "drives no wheeled vehicles";
    static constexpr std::string_view kWithoutTrackedVehicles = "drives no tracked vehicles";
    static constexpr std::string_view kWithoutSoftBodies = "simulates no soft bodies";
    static constexpr std::string_view kWithoutBuoyancy = "floats no bodies";
    static constexpr std::string_view kWithoutSnapshots = "saves no states";
    static constexpr std::string_view kWithoutMutableCompounds = "changes no children of a compound";
    static constexpr std::string_view kWithoutMotionLocks = "locks no motion of a body";
    static constexpr std::string_view kWithoutMotionQuality = "sweeps no fast body along its way";
    static constexpr std::string_view kWithoutCombineRules = "combines materials only by their average";
    static constexpr std::string_view kWithoutOriginShift = "moves no world to a new origin";
    static constexpr std::string_view kWithoutDebugDrawing = "draws no debug view";

    // Finds the first function that the table lacks for a capability that the backend names, or gives for one that it does not name.
    [[nodiscard]] std::optional<haylen::core::ContractCapabilities::Mismatch> findMismatch(const PhysicsCapabilities3D& capabilities) const noexcept {
        if (const auto found = haylen::core::ContractCapabilities::find("contactFilter", capabilities.contactFilter, {{"setContactFilter", table->setContactFilter != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("debugDrawing", capabilities.debugDrawing, {{"drawDebug", table->drawDebug != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("originShift", capabilities.originShift, {{"shiftOrigin", table->shiftOrigin != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("snapshots", capabilities.snapshots, {{"computeStateHash", table->computeStateHash != nullptr}, {"saveState", table->saveState != nullptr}, {"restoreState", table->restoreState != nullptr}, {"computeLayoutHash", table->computeLayoutHash != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("motionQuality", capabilities.motionQuality, {{"getMotionQuality", table->getMotionQuality != nullptr}, {"setMotionQuality", table->setMotionQuality != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("motionLocks", capabilities.motionLocks, {{"getMotionLocks", table->getMotionLocks != nullptr}, {"setMotionLocks", table->setMotionLocks != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("combineRules", capabilities.combineRules, {{"getCombineRule", table->getCombineRule != nullptr}, {"setCombineRule", table->setCombineRule != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("articulations", capabilities.articulations, {{"getBodyInverseInertia", table->getBodyInverseInertia != nullptr}, {"takeBodyForces", table->takeBodyForces != nullptr}, {"readJointRows", table->readJointRows != nullptr}, {"markJointSolved", table->markJointSolved != nullptr}, {"collideContacts", table->collideContacts != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("buoyancy", capabilities.buoyancy, {{"applyBuoyancy", table->applyBuoyancy != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("ignoredPairs", capabilities.ignoredPairs, {{"addIgnoredPair", table->addIgnoredPair != nullptr}, {"removeIgnoredPair", table->removeIgnoredPair != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("mutableCompounds", capabilities.mutableCompounds, {{"getChildCount", table->getChildCount != nullptr}, {"addChild", table->addChild != nullptr}, {"removeChild", table->removeChild != nullptr}, {"setChildTransform", table->setChildTransform != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("joints", capabilities.joints, {{"addJoint", table->addJoint != nullptr}, {"destroyJoint", table->destroyJoint != nullptr}, {"isJointValid", table->isJointValid != nullptr}, {"getJointType", table->getJointType != nullptr}, {"getJointBodies", table->getJointBodies != nullptr}, {"isJointEnabled", table->isJointEnabled != nullptr}, {"enableJoint", table->enableJoint != nullptr}, {"disableJoint", table->disableJoint != nullptr}, {"getJointPriority", table->getJointPriority != nullptr}, {"setJointPriority", table->setJointPriority != nullptr}, {"getJointLoad", table->getJointLoad != nullptr}, {"getJointValue", table->getJointValue != nullptr}, {"setJointValue", table->setJointValue != nullptr}, {"setJointLimits", table->setJointLimits != nullptr}, {"getLimitSpring", table->getLimitSpring != nullptr}, {"setLimitSpring", table->setLimitSpring != nullptr}, {"getJointMotor", table->getJointMotor != nullptr}, {"setJointMotor", table->setJointMotor != nullptr}, {"collectJoints", table->collectJoints != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("jointDrives", capabilities.jointDrives, {{"getTargetRotation", table->getTargetRotation != nullptr}, {"setTargetRotation", table->setTargetRotation != nullptr}, {"getTargetAngularVelocity", table->getTargetAngularVelocity != nullptr}, {"setTargetAngularVelocity", table->setTargetAngularVelocity != nullptr}, {"getJointAxis", table->getJointAxis != nullptr}, {"setJointAxis", table->setJointAxis != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("characters", capabilities.characters, {{"createCharacter", table->createCharacter != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("rigidCharacters", capabilities.rigidCharacters, {{"createRigidCharacter", table->createRigidCharacter != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("wheeledVehicles", capabilities.wheeledVehicles, {{"createWheeledVehicle", table->createWheeledVehicle != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("trackedVehicles", capabilities.trackedVehicles, {{"createTrackedVehicle", table->createTrackedVehicle != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("softBodies", capabilities.softBodies, {{"addSoftBody", table->addSoftBody != nullptr}, {"destroySoftBody", table->destroySoftBody != nullptr}, {"isSoftBodyValid", table->isSoftBodyValid != nullptr}, {"getSoftBodyBounds", table->getSoftBodyBounds != nullptr}, {"isSoftBodyAwake", table->isSoftBodyAwake != nullptr}, {"wakeSoftBody", table->wakeSoftBody != nullptr}, {"sleepSoftBody", table->sleepSoftBody != nullptr}, {"getSoftBodyIterations", table->getSoftBodyIterations != nullptr}, {"setSoftBodyIterations", table->setSoftBodyIterations != nullptr}, {"getSoftBodyValue", table->getSoftBodyValue != nullptr}, {"setSoftBodyValue", table->setSoftBodyValue != nullptr}, {"getSoftBodyFilter", table->getSoftBodyFilter != nullptr}, {"setSoftBodyFilter", table->setSoftBodyFilter != nullptr}, {"readSoftBodyVertices", table->readSoftBodyVertices != nullptr}, {"writeSoftBodyVelocities", table->writeSoftBodyVelocities != nullptr}, {"isSoftBodyVertexPinned", table->isSoftBodyVertexPinned != nullptr}, {"pinSoftBodyVertex", table->pinSoftBodyVertex != nullptr}, {"unpinSoftBodyVertex", table->unpinSoftBodyVertex != nullptr}, {"moveSoftBodyVertex", table->moveSoftBodyVertex != nullptr}, {"blowSoftBody", table->blowSoftBody != nullptr}, {"skinSoftBody", table->skinSoftBody != nullptr}, {"collectSoftBodies", table->collectSoftBodies != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("rayQueries", capabilities.rayQueries, {{"castRay", table->castRay != nullptr}, {"castRayAll", table->castRayAll != nullptr}})) {
            return found;
        }
        if (const auto found = haylen::core::ContractCapabilities::find("shapeQueries", capabilities.shapeQueries, {{"castShape", table->castShape != nullptr}, {"castShapeAll", table->castShapeAll != nullptr}, {"collideShape", table->collideShape != nullptr}, {"queryPoint", table->queryPoint != nullptr}, {"querySphere", table->querySphere != nullptr}, {"queryBox", table->queryBox != nullptr}})) {
            return found;
        }
        return std::nullopt;
    }

    [[nodiscard]] Simulation3DClient::StepReport step(float deltaSeconds) const noexcept {
        HaylenPhysics3DSimulation3DStepReport result{};
        table->step(self, deltaSeconds, &result);
        return Simulation3DClient::StepReport::fromC(result);
    }

    void readEvents(HaylenSink events) const noexcept {
        table->readEvents(self, events);
    }

    void setContactFilter(ContactFilter3DClient filter) const {
        if (table->setContactFilter == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend lets no listener take part in its contacts.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setContactFilter(self, filter.getObject(), failure.getError());
        failure.check(code, kName, "setContactFilter");
    }

    void configure(const Simulation3DClient::Settings& options) const {
        const HaylenPhysics3DSimulation3DSettings optionsValue = Simulation3DClient::Settings::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    [[nodiscard]] Simulation3DClient::Stats getStats() const noexcept {
        HaylenPhysics3DSimulation3DStats result{};
        table->getStats(self, &result);
        return Simulation3DClient::Stats::fromC(result);
    }

    void drawDebug(haylen::debug::DebugDrawClient target) const {
        if (table->drawDebug == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend draws no debug view.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawDebug(self, target.getObject(), failure.getError());
        failure.check(code, kName, "drawDebug");
    }

    void shiftOrigin(haylen::math::Vec3 offset) const {
        if (table->shiftOrigin == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend moves no world to a new origin.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->shiftOrigin(self, haylen::core::ContractValues::toC(offset), failure.getError());
        failure.check(code, kName, "shiftOrigin");
    }

    [[nodiscard]] std::uint64_t computeStateHash() const {
        if (table->computeStateHash == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend saves no states.");
        }
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->computeStateHash(self, &result, failure.getError());
        failure.check(code, kName, "computeStateHash");
        return result;
    }

    void saveState(HaylenSink bytes) const {
        if (table->saveState == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend saves no states.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->saveState(self, bytes, failure.getError());
        failure.check(code, kName, "saveState");
    }

    [[nodiscard]] bool restoreState(std::span<const std::byte> state) const {
        if (table->restoreState == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend saves no states.");
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restoreState(self, haylen::core::ContractValues::toC(state), &result, failure.getError());
        failure.check(code, kName, "restoreState");
        return result;
    }

    [[nodiscard]] std::uint64_t computeLayoutHash() const {
        if (table->computeLayoutHash == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend saves no states.");
        }
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->computeLayoutHash(self, &result, failure.getError());
        failure.check(code, kName, "computeLayoutHash");
        return result;
    }

    [[nodiscard]] HaylenHandle addBody(const Simulation3DClient::BodyOptions& options) const {
        const HaylenPhysics3DSimulation3DBodyOptions optionsValue = Simulation3DClient::BodyOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addBody(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "addBody");
        return result;
    }

    void destroyBody(HaylenHandle body) const noexcept {
        table->destroyBody(self, body);
    }

    [[nodiscard]] bool isBodyValid(HaylenHandle body) const noexcept {
        return table->isBodyValid(self, body);
    }

    [[nodiscard]] Simulation3DClient::BodyOwner getBodyOwner(HaylenHandle body) const noexcept {
        return static_cast<Simulation3DClient::BodyOwner>(table->getBodyOwner(self, body));
    }

    void setBodyOwner(HaylenHandle body, Simulation3DClient::BodyOwner value) const noexcept {
        table->setBodyOwner(self, body, static_cast<std::uint32_t>(value));
    }

    [[nodiscard]] std::uint64_t getBodySlot(HaylenHandle body) const noexcept {
        return table->getBodySlot(self, body);
    }

    [[nodiscard]] Simulation3DClient::BodyType getBodyType(HaylenHandle body) const noexcept {
        return static_cast<Simulation3DClient::BodyType>(table->getBodyType(self, body));
    }

    void setBodyType(HaylenHandle body, Simulation3DClient::BodyType value) const noexcept {
        table->setBodyType(self, body, static_cast<std::uint32_t>(value));
    }

    [[nodiscard]] Simulation3DClient::MotionQuality getMotionQuality(HaylenHandle body) const noexcept {
        if (table->getMotionQuality == nullptr) {
            return Simulation3DClient::MotionQuality::Discrete;
        }
        return static_cast<Simulation3DClient::MotionQuality>(table->getMotionQuality(self, body));
    }

    void setMotionQuality(HaylenHandle body, Simulation3DClient::MotionQuality value) const {
        if (table->setMotionQuality == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend sweeps no fast body along its way.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMotionQuality(self, body, static_cast<std::uint32_t>(value), failure.getError());
        failure.check(code, kName, "setMotionQuality");
    }

    [[nodiscard]] Simulation3DClient::MotionLocks getMotionLocks(HaylenHandle body) const noexcept {
        if (table->getMotionLocks == nullptr) {
            return {};
        }
        HaylenPhysics3DSimulation3DMotionLocks result{};
        table->getMotionLocks(self, body, &result);
        return Simulation3DClient::MotionLocks::fromC(result);
    }

    void setMotionLocks(HaylenHandle body, const Simulation3DClient::MotionLocks& value) const {
        if (table->setMotionLocks == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend locks no motion of a body.");
        }
        const HaylenPhysics3DSimulation3DMotionLocks valueValue = Simulation3DClient::MotionLocks::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMotionLocks(self, body, &valueValue, failure.getError());
        failure.check(code, kName, "setMotionLocks");
    }

    [[nodiscard]] BodyTransform3D getBodyTransform(HaylenHandle body) const noexcept {
        HaylenPhysics3DBodyTransform3D result{};
        table->getBodyTransform(self, body, &result);
        return BodyTransform3D::fromC(result);
    }

    void setBodyTransform(HaylenHandle body, const BodyTransform3D& value) const {
        const HaylenPhysics3DBodyTransform3D valueValue = BodyTransform3D::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBodyTransform(self, body, &valueValue, failure.getError());
        failure.check(code, kName, "setBodyTransform");
    }

    void moveBody(HaylenHandle body, const BodyTransform3D& target, float seconds) const {
        const HaylenPhysics3DBodyTransform3D targetValue = BodyTransform3D::toC(target);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->moveBody(self, body, &targetValue, seconds, failure.getError());
        failure.check(code, kName, "moveBody");
    }

    void readBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) const noexcept {
        table->readBodyTransforms(self, bodies.data(), bodies.size(), values);
    }

    void writeBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) const noexcept {
        table->writeBodyTransforms(self, bodies.data(), bodies.size(), values);
    }

    [[nodiscard]] haylen::math::Vec3 getBodyVector(HaylenHandle body, Simulation3DClient::BodyVector which) const noexcept {
        return haylen::core::ContractValues::fromC(table->getBodyVector(self, body, static_cast<std::uint32_t>(which)));
    }

    void setBodyVector(HaylenHandle body, Simulation3DClient::BodyVector which, haylen::math::Vec3 value) const noexcept {
        table->setBodyVector(self, body, static_cast<std::uint32_t>(which), haylen::core::ContractValues::toC(value));
    }

    [[nodiscard]] float getBodyValue(HaylenHandle body, Simulation3DClient::BodyValue which) const noexcept {
        return table->getBodyValue(self, body, static_cast<std::uint32_t>(which));
    }

    void setBodyValue(HaylenHandle body, Simulation3DClient::BodyValue which, float value) const noexcept {
        table->setBodyValue(self, body, static_cast<std::uint32_t>(which), value);
    }

    [[nodiscard]] bool hasBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) const noexcept {
        return table->hasBodyFlag(self, body, static_cast<std::uint32_t>(which));
    }

    void enableBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) const noexcept {
        table->enableBodyFlag(self, body, static_cast<std::uint32_t>(which));
    }

    void disableBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) const noexcept {
        table->disableBodyFlag(self, body, static_cast<std::uint32_t>(which));
    }

    [[nodiscard]] Simulation3DClient::CombineRule getCombineRule(HaylenHandle body, Simulation3DClient::BodyMaterial which) const noexcept {
        if (table->getCombineRule == nullptr) {
            return Simulation3DClient::CombineRule::Average;
        }
        return static_cast<Simulation3DClient::CombineRule>(table->getCombineRule(self, body, static_cast<std::uint32_t>(which)));
    }

    void setCombineRule(HaylenHandle body, Simulation3DClient::BodyMaterial which, Simulation3DClient::CombineRule value) const {
        if (table->setCombineRule == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend combines materials only by their average.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setCombineRule(self, body, static_cast<std::uint32_t>(which), static_cast<std::uint32_t>(value), failure.getError());
        failure.check(code, kName, "setCombineRule");
    }

    void resetMass(HaylenHandle body) const noexcept {
        table->resetMass(self, body);
    }

    [[nodiscard]] haylen::math::Vec3 getVelocityAt(HaylenHandle body, haylen::math::Vec3 point) const {
        if (table->getVelocityAt == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The world works the velocity out from the velocities and the center of mass of the body.");
        }
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getVelocityAt(self, body, haylen::core::ContractValues::toC(point), &result, failure.getError());
        failure.check(code, kName, "getVelocityAt");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] haylen::math::Mat3 getBodyInverseInertia(HaylenHandle body) const {
        if (table->getBodyInverseInertia == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
        }
        HaylenMat3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBodyInverseInertia(self, body, &result, failure.getError());
        failure.check(code, kName, "getBodyInverseInertia");
        return haylen::core::ContractValues::fromC(result);
    }

    void pushBody(HaylenHandle body, const Simulation3DClient::Push& push) const {
        const HaylenPhysics3DSimulation3DPush pushValue = Simulation3DClient::Push::toC(push);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pushBody(self, body, &pushValue, failure.getError());
        failure.check(code, kName, "pushBody");
    }

    [[nodiscard]] haylen::math::Box3D getBodyBounds(HaylenHandle body) const noexcept {
        return haylen::core::ContractValues::fromC(table->getBodyBounds(self, body));
    }

    [[nodiscard]] bool applyBuoyancy(HaylenHandle body, const Simulation3DClient::Water& water) const {
        if (table->applyBuoyancy == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend floats no bodies.");
        }
        const HaylenPhysics3DSimulation3DWater waterValue = Simulation3DClient::Water::toC(water);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyBuoyancy(self, body, &waterValue, &result, failure.getError());
        failure.check(code, kName, "applyBuoyancy");
        return result;
    }

    [[nodiscard]] Simulation3DClient::Forces takeBodyForces(HaylenHandle body) const {
        if (table->takeBodyForces == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
        }
        HaylenPhysics3DSimulation3DForces result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->takeBodyForces(self, body, &result, failure.getError());
        failure.check(code, kName, "takeBodyForces");
        return Simulation3DClient::Forces::fromC(result);
    }

    void addIgnoredPair(HaylenHandle first, HaylenHandle second) const {
        if (table->addIgnoredPair == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend lets no pair of bodies pass through each other.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addIgnoredPair(self, first, second, failure.getError());
        failure.check(code, kName, "addIgnoredPair");
    }

    void removeIgnoredPair(HaylenHandle first, HaylenHandle second) const noexcept {
        if (table->removeIgnoredPair == nullptr) {
            return;
        }
        table->removeIgnoredPair(self, first, second);
    }

    void readJointRows(HaylenHandle body, HaylenSink rows) const {
        if (table->readJointRows == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readJointRows(self, body, rows, failure.getError());
        failure.check(code, kName, "readJointRows");
    }

    void markJointSolved(HaylenHandle joint, const Simulation3DClient::Forces& load) const {
        if (table->markJointSolved == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
        }
        const HaylenPhysics3DSimulation3DForces loadValue = Simulation3DClient::Forces::toC(load);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->markJointSolved(self, joint, &loadValue, failure.getError());
        failure.check(code, kName, "markJointSolved");
    }

    [[nodiscard]] Simulation3DClient::Events getBodyEvents(HaylenHandle body) const noexcept {
        HaylenPhysics3DSimulation3DEvents result{};
        table->getBodyEvents(self, body, &result);
        return Simulation3DClient::Events::fromC(result);
    }

    void setBodyEvents(HaylenHandle body, const Simulation3DClient::Events& value) const {
        const HaylenPhysics3DSimulation3DEvents valueValue = Simulation3DClient::Events::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBodyEvents(self, body, &valueValue, failure.getError());
        failure.check(code, kName, "setBodyEvents");
    }

    [[nodiscard]] Simulation3DClient::Filter getBodyFilter(HaylenHandle body) const noexcept {
        HaylenPhysics3DSimulation3DFilter result{};
        table->getBodyFilter(self, body, &result);
        return Simulation3DClient::Filter::fromC(result);
    }

    void setBodyFilter(HaylenHandle body, const Simulation3DClient::Filter& value) const {
        const HaylenPhysics3DSimulation3DFilter valueValue = Simulation3DClient::Filter::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBodyFilter(self, body, &valueValue, failure.getError());
        failure.check(code, kName, "setBodyFilter");
    }

    [[nodiscard]] Shape3DClient getBodyShape(HaylenHandle body) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBodyShape(self, body, &result, failure.getError());
        failure.check(code, kName, "getBodyShape");
        failure.requireWhole<Shape3DClient>(result, kName, "getBodyShape");
        return Shape3DClient(result);
    }

    void setBodyShape(HaylenHandle body, Shape3DClient shape, const Simulation3DClient::ShapeChange& change) const {
        const HaylenPhysics3DSimulation3DShapeChange changeValue = Simulation3DClient::ShapeChange::toC(change);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBodyShape(self, body, shape.getObject(), &changeValue, failure.getError());
        failure.check(code, kName, "setBodyShape");
    }

    [[nodiscard]] std::uint64_t getChildCount(HaylenHandle body) const noexcept {
        if (table->getChildCount == nullptr) {
            return 0;
        }
        return table->getChildCount(self, body);
    }

    [[nodiscard]] std::uint64_t addChild(HaylenHandle body, const ShapeChild3D& child) const {
        if (table->addChild == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend changes no children of a compound.");
        }
        const HaylenPhysics3DShapeChild3D childValue = ShapeChild3D::toC(child);
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addChild(self, body, &childValue, &result, failure.getError());
        failure.check(code, kName, "addChild");
        return result;
    }

    void removeChild(HaylenHandle body, std::uint64_t index) const {
        if (table->removeChild == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend changes no children of a compound.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeChild(self, body, index, failure.getError());
        failure.check(code, kName, "removeChild");
    }

    void setChildTransform(HaylenHandle body, std::uint64_t index, const BodyTransform3D& value) const {
        if (table->setChildTransform == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend changes no children of a compound.");
        }
        const HaylenPhysics3DBodyTransform3D valueValue = BodyTransform3D::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setChildTransform(self, body, index, &valueValue, failure.getError());
        failure.check(code, kName, "setChildTransform");
    }

    [[nodiscard]] HaylenHandle addJoint(const Simulation3DClient::JointOptions& options) const {
        if (table->addJoint == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no joints.");
        }
        const HaylenPhysics3DSimulation3DJointOptions optionsValue = Simulation3DClient::JointOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addJoint(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "addJoint");
        return result;
    }

    void destroyJoint(HaylenHandle joint) const noexcept {
        if (table->destroyJoint == nullptr) {
            return;
        }
        table->destroyJoint(self, joint);
    }

    [[nodiscard]] bool isJointValid(HaylenHandle joint) const noexcept {
        if (table->isJointValid == nullptr) {
            return false;
        }
        return table->isJointValid(self, joint);
    }

    [[nodiscard]] Simulation3DClient::JointType getJointType(HaylenHandle joint) const noexcept {
        if (table->getJointType == nullptr) {
            return Simulation3DClient::JointType::Fixed;
        }
        return static_cast<Simulation3DClient::JointType>(table->getJointType(self, joint));
    }

    [[nodiscard]] Simulation3DClient::JointBodies getJointBodies(HaylenHandle joint) const noexcept {
        if (table->getJointBodies == nullptr) {
            return {};
        }
        HaylenPhysics3DSimulation3DJointBodies result{};
        table->getJointBodies(self, joint, &result);
        return Simulation3DClient::JointBodies::fromC(result);
    }

    [[nodiscard]] bool isJointEnabled(HaylenHandle joint) const noexcept {
        if (table->isJointEnabled == nullptr) {
            return false;
        }
        return table->isJointEnabled(self, joint);
    }

    void enableJoint(HaylenHandle joint) const noexcept {
        if (table->enableJoint == nullptr) {
            return;
        }
        table->enableJoint(self, joint);
    }

    void disableJoint(HaylenHandle joint) const noexcept {
        if (table->disableJoint == nullptr) {
            return;
        }
        table->disableJoint(self, joint);
    }

    [[nodiscard]] std::int32_t getJointPriority(HaylenHandle joint) const noexcept {
        if (table->getJointPriority == nullptr) {
            return 0;
        }
        return table->getJointPriority(self, joint);
    }

    void setJointPriority(HaylenHandle joint, std::int32_t value) const noexcept {
        if (table->setJointPriority == nullptr) {
            return;
        }
        table->setJointPriority(self, joint, value);
    }

    [[nodiscard]] Simulation3DClient::Load getJointLoad(HaylenHandle joint) const noexcept {
        if (table->getJointLoad == nullptr) {
            return {};
        }
        HaylenPhysics3DSimulation3DLoad result{};
        table->getJointLoad(self, joint, &result);
        return Simulation3DClient::Load::fromC(result);
    }

    [[nodiscard]] float getJointValue(HaylenHandle joint, Simulation3DClient::JointValue which) const noexcept {
        if (table->getJointValue == nullptr) {
            return 0.0F;
        }
        return table->getJointValue(self, joint, static_cast<std::uint32_t>(which));
    }

    void setJointValue(HaylenHandle joint, Simulation3DClient::JointValue which, float value) const noexcept {
        if (table->setJointValue == nullptr) {
            return;
        }
        table->setJointValue(self, joint, static_cast<std::uint32_t>(which), value);
    }

    void setJointLimits(HaylenHandle joint, float lower, float upper) const noexcept {
        if (table->setJointLimits == nullptr) {
            return;
        }
        table->setJointLimits(self, joint, lower, upper);
    }

    [[nodiscard]] Simulation3DClient::Spring getLimitSpring(HaylenHandle joint) const noexcept {
        if (table->getLimitSpring == nullptr) {
            return {};
        }
        HaylenPhysics3DSimulation3DSpring result{};
        table->getLimitSpring(self, joint, &result);
        return Simulation3DClient::Spring::fromC(result);
    }

    void setLimitSpring(HaylenHandle joint, const Simulation3DClient::Spring& value) const {
        if (table->setLimitSpring == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no joints.");
        }
        const HaylenPhysics3DSimulation3DSpring valueValue = Simulation3DClient::Spring::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLimitSpring(self, joint, &valueValue, failure.getError());
        failure.check(code, kName, "setLimitSpring");
    }

    [[nodiscard]] Simulation3DClient::Motor getJointMotor(HaylenHandle joint, Simulation3DClient::MotorSlot slot) const noexcept {
        if (table->getJointMotor == nullptr) {
            return {};
        }
        HaylenPhysics3DSimulation3DMotor result{};
        table->getJointMotor(self, joint, static_cast<std::uint32_t>(slot), &result);
        return Simulation3DClient::Motor::fromC(result);
    }

    void setJointMotor(HaylenHandle joint, Simulation3DClient::MotorSlot slot, const Simulation3DClient::Motor& value) const {
        if (table->setJointMotor == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no joints.");
        }
        const HaylenPhysics3DSimulation3DMotor valueValue = Simulation3DClient::Motor::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setJointMotor(self, joint, static_cast<std::uint32_t>(slot), &valueValue, failure.getError());
        failure.check(code, kName, "setJointMotor");
    }

    [[nodiscard]] haylen::math::Quat getTargetRotation(HaylenHandle joint) const {
        if (table->getTargetRotation == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
        }
        HaylenQuat result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTargetRotation(self, joint, &result, failure.getError());
        failure.check(code, kName, "getTargetRotation");
        return haylen::core::ContractValues::fromC(result);
    }

    void setTargetRotation(HaylenHandle joint, haylen::math::Quat value) const {
        if (table->setTargetRotation == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTargetRotation(self, joint, haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "setTargetRotation");
    }

    [[nodiscard]] haylen::math::Vec3 getTargetAngularVelocity(HaylenHandle joint) const {
        if (table->getTargetAngularVelocity == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
        }
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTargetAngularVelocity(self, joint, &result, failure.getError());
        failure.check(code, kName, "getTargetAngularVelocity");
        return haylen::core::ContractValues::fromC(result);
    }

    void setTargetAngularVelocity(HaylenHandle joint, haylen::math::Vec3 value) const {
        if (table->setTargetAngularVelocity == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTargetAngularVelocity(self, joint, haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "setTargetAngularVelocity");
    }

    [[nodiscard]] Simulation3DClient::AxisSettings getJointAxis(HaylenHandle joint, Simulation3DClient::JointAxis axis) const {
        if (table->getJointAxis == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
        }
        HaylenPhysics3DSimulation3DAxisSettings result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getJointAxis(self, joint, static_cast<std::uint32_t>(axis), &result, failure.getError());
        failure.check(code, kName, "getJointAxis");
        return Simulation3DClient::AxisSettings::fromC(result);
    }

    void setJointAxis(HaylenHandle joint, Simulation3DClient::JointAxis axis, const Simulation3DClient::AxisSettings& value) const {
        if (table->setJointAxis == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
        }
        const HaylenPhysics3DSimulation3DAxisSettings valueValue = Simulation3DClient::AxisSettings::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setJointAxis(self, joint, static_cast<std::uint32_t>(axis), &valueValue, failure.getError());
        failure.check(code, kName, "setJointAxis");
    }

    [[nodiscard]] CharacterMotion3DClient createCharacter(const CharacterMotion3DClient::Options& options) const {
        if (table->createCharacter == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend moves no characters.");
        }
        const HaylenPhysics3DCharacterMotion3DOptions optionsValue = CharacterMotion3DClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createCharacter(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createCharacter");
        failure.requireWhole<CharacterMotion3DClient>(result, kName, "createCharacter");
        return CharacterMotion3DClient(result);
    }

    [[nodiscard]] RigidCharacterMotion3DClient createRigidCharacter(const RigidCharacterMotion3DClient::Options& options) const {
        if (table->createRigidCharacter == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend moves no rigid characters.");
        }
        const HaylenPhysics3DRigidCharacterMotion3DOptions optionsValue = RigidCharacterMotion3DClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createRigidCharacter(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createRigidCharacter");
        failure.requireWhole<RigidCharacterMotion3DClient>(result, kName, "createRigidCharacter");
        return RigidCharacterMotion3DClient(result);
    }

    [[nodiscard]] WheeledVehicleMotion3DClient createWheeledVehicle(HaylenHandle chassis, const WheeledVehicleMotion3DClient::Options& options) const {
        if (table->createWheeledVehicle == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no wheeled vehicles.");
        }
        const HaylenPhysics3DWheeledVehicleMotion3DOptions optionsValue = WheeledVehicleMotion3DClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createWheeledVehicle(self, chassis, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createWheeledVehicle");
        failure.requireWhole<WheeledVehicleMotion3DClient>(result, kName, "createWheeledVehicle");
        return WheeledVehicleMotion3DClient(result);
    }

    [[nodiscard]] TrackedVehicleMotion3DClient createTrackedVehicle(HaylenHandle chassis, const TrackedVehicleMotion3DClient::Options& options) const {
        if (table->createTrackedVehicle == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no tracked vehicles.");
        }
        const HaylenPhysics3DTrackedVehicleMotion3DOptions optionsValue = TrackedVehicleMotion3DClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createTrackedVehicle(self, chassis, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createTrackedVehicle");
        failure.requireWhole<TrackedVehicleMotion3DClient>(result, kName, "createTrackedVehicle");
        return TrackedVehicleMotion3DClient(result);
    }

    [[nodiscard]] HaylenHandle addSoftBody(const Simulation3DClient::SoftBodyOptions& options) const {
        if (table->addSoftBody == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
        }
        const HaylenPhysics3DSimulation3DSoftBodyOptions optionsValue = Simulation3DClient::SoftBodyOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addSoftBody(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "addSoftBody");
        return result;
    }

    void destroySoftBody(HaylenHandle softBody) const noexcept {
        if (table->destroySoftBody == nullptr) {
            return;
        }
        table->destroySoftBody(self, softBody);
    }

    [[nodiscard]] bool isSoftBodyValid(HaylenHandle softBody) const noexcept {
        if (table->isSoftBodyValid == nullptr) {
            return false;
        }
        return table->isSoftBodyValid(self, softBody);
    }

    [[nodiscard]] haylen::math::Box3D getSoftBodyBounds(HaylenHandle softBody) const noexcept {
        if (table->getSoftBodyBounds == nullptr) {
            return {};
        }
        return haylen::core::ContractValues::fromC(table->getSoftBodyBounds(self, softBody));
    }

    [[nodiscard]] bool isSoftBodyAwake(HaylenHandle softBody) const noexcept {
        if (table->isSoftBodyAwake == nullptr) {
            return false;
        }
        return table->isSoftBodyAwake(self, softBody);
    }

    void wakeSoftBody(HaylenHandle softBody) const noexcept {
        if (table->wakeSoftBody == nullptr) {
            return;
        }
        table->wakeSoftBody(self, softBody);
    }

    void sleepSoftBody(HaylenHandle softBody) const noexcept {
        if (table->sleepSoftBody == nullptr) {
            return;
        }
        table->sleepSoftBody(self, softBody);
    }

    [[nodiscard]] std::int32_t getSoftBodyIterations(HaylenHandle softBody) const noexcept {
        if (table->getSoftBodyIterations == nullptr) {
            return 0;
        }
        return table->getSoftBodyIterations(self, softBody);
    }

    void setSoftBodyIterations(HaylenHandle softBody, std::int32_t value) const noexcept {
        if (table->setSoftBodyIterations == nullptr) {
            return;
        }
        table->setSoftBodyIterations(self, softBody, value);
    }

    [[nodiscard]] float getSoftBodyValue(HaylenHandle softBody, Simulation3DClient::SoftBodyValue which) const noexcept {
        if (table->getSoftBodyValue == nullptr) {
            return 0.0F;
        }
        return table->getSoftBodyValue(self, softBody, static_cast<std::uint32_t>(which));
    }

    void setSoftBodyValue(HaylenHandle softBody, Simulation3DClient::SoftBodyValue which, float value) const noexcept {
        if (table->setSoftBodyValue == nullptr) {
            return;
        }
        table->setSoftBodyValue(self, softBody, static_cast<std::uint32_t>(which), value);
    }

    [[nodiscard]] Simulation3DClient::Filter getSoftBodyFilter(HaylenHandle softBody) const noexcept {
        if (table->getSoftBodyFilter == nullptr) {
            return {};
        }
        HaylenPhysics3DSimulation3DFilter result{};
        table->getSoftBodyFilter(self, softBody, &result);
        return Simulation3DClient::Filter::fromC(result);
    }

    void setSoftBodyFilter(HaylenHandle softBody, const Simulation3DClient::Filter& value) const {
        if (table->setSoftBodyFilter == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
        }
        const HaylenPhysics3DSimulation3DFilter valueValue = Simulation3DClient::Filter::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSoftBodyFilter(self, softBody, &valueValue, failure.getError());
        failure.check(code, kName, "setSoftBodyFilter");
    }

    void readSoftBodyVertices(HaylenHandle softBody, Simulation3DClient::VertexData which, varn_dataview* values) const noexcept {
        if (table->readSoftBodyVertices == nullptr) {
            return;
        }
        table->readSoftBodyVertices(self, softBody, static_cast<std::uint32_t>(which), values);
    }

    void writeSoftBodyVelocities(HaylenHandle softBody, varn_dataview* values) const noexcept {
        if (table->writeSoftBodyVelocities == nullptr) {
            return;
        }
        table->writeSoftBodyVelocities(self, softBody, values);
    }

    [[nodiscard]] bool isSoftBodyVertexPinned(HaylenHandle softBody, std::uint32_t vertex) const noexcept {
        if (table->isSoftBodyVertexPinned == nullptr) {
            return false;
        }
        return table->isSoftBodyVertexPinned(self, softBody, vertex);
    }

    void pinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) const noexcept {
        if (table->pinSoftBodyVertex == nullptr) {
            return;
        }
        table->pinSoftBodyVertex(self, softBody, vertex);
    }

    void unpinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) const noexcept {
        if (table->unpinSoftBodyVertex == nullptr) {
            return;
        }
        table->unpinSoftBodyVertex(self, softBody, vertex);
    }

    void moveSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex, haylen::math::Vec3 target, float seconds) const noexcept {
        if (table->moveSoftBodyVertex == nullptr) {
            return;
        }
        table->moveSoftBodyVertex(self, softBody, vertex, haylen::core::ContractValues::toC(target), seconds);
    }

    void blowSoftBody(HaylenHandle softBody, const Simulation3DClient::Air& air) const {
        if (table->blowSoftBody == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
        }
        const HaylenPhysics3DSimulation3DAir airValue = Simulation3DClient::Air::toC(air);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->blowSoftBody(self, softBody, &airValue, failure.getError());
        failure.check(code, kName, "blowSoftBody");
    }

    void skinSoftBody(HaylenHandle softBody, const Simulation3DClient::Skin& skin) const {
        if (table->skinSoftBody == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
        }
        const HaylenPhysics3DSimulation3DSkin skinValue = Simulation3DClient::Skin::toC(skin);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->skinSoftBody(self, softBody, &skinValue, failure.getError());
        failure.check(code, kName, "skinSoftBody");
    }

    void collectSoftBodies(haylen::math::Box3D box, std::uint32_t mask, HaylenSink softBodies) const noexcept {
        if (table->collectSoftBodies == nullptr) {
            return;
        }
        table->collectSoftBodies(self, haylen::core::ContractValues::toC(box), mask, softBodies);
    }

    void collectActiveBodies(HaylenSink bodies) const noexcept {
        table->collectActiveBodies(self, bodies);
    }

    void collectBodies(HaylenSink bodies) const noexcept {
        table->collectBodies(self, bodies);
    }

    void collectJoints(HaylenSink joints) const noexcept {
        if (table->collectJoints == nullptr) {
            return;
        }
        table->collectJoints(self, joints);
    }

    [[nodiscard]] haylen::math::Box3D getBounds() const noexcept {
        return haylen::core::ContractValues::fromC(table->getBounds(self));
    }

    [[nodiscard]] Simulation3DClient::Hit castRay(const Simulation3DClient::Ray& ray, Simulation3DClient::Collect collect, const Simulation3DClient::QueryFilter& filter) const {
        if (table->castRay == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts no rays.");
        }
        const HaylenPhysics3DSimulation3DRay rayValue = Simulation3DClient::Ray::toC(ray);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        HaylenPhysics3DSimulation3DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castRay(self, &rayValue, static_cast<std::uint32_t>(collect), &filterValue, &result, failure.getError());
        failure.check(code, kName, "castRay");
        return Simulation3DClient::Hit::fromC(result);
    }

    void castRayAll(const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) const {
        if (table->castRayAll == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts no rays.");
        }
        const HaylenPhysics3DSimulation3DRay rayValue = Simulation3DClient::Ray::toC(ray);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castRayAll(self, &rayValue, &filterValue, hits, failure.getError());
        failure.check(code, kName, "castRayAll");
    }

    [[nodiscard]] Simulation3DClient::Hit castShape(const Simulation3DClient::ShapeCast& cast, Simulation3DClient::Collect collect, const Simulation3DClient::QueryFilter& filter) const {
        if (table->castShape == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
        }
        const HaylenPhysics3DSimulation3DShapeCast castValue = Simulation3DClient::ShapeCast::toC(cast);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        HaylenPhysics3DSimulation3DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShape(self, &castValue, static_cast<std::uint32_t>(collect), &filterValue, &result, failure.getError());
        failure.check(code, kName, "castShape");
        return Simulation3DClient::Hit::fromC(result);
    }

    void castShapeAll(const Simulation3DClient::ShapeCast& cast, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) const {
        if (table->castShapeAll == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
        }
        const HaylenPhysics3DSimulation3DShapeCast castValue = Simulation3DClient::ShapeCast::toC(cast);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShapeAll(self, &castValue, &filterValue, hits, failure.getError());
        failure.check(code, kName, "castShapeAll");
    }

    void collideShape(const Simulation3DClient::PlacedShape& placed, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) const {
        if (table->collideShape == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
        }
        const HaylenPhysics3DSimulation3DPlacedShape placedValue = Simulation3DClient::PlacedShape::toC(placed);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->collideShape(self, &placedValue, &filterValue, hits, failure.getError());
        failure.check(code, kName, "collideShape");
    }

    void collideContacts(const Simulation3DClient::PlacedShape& placed, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) const {
        if (table->collideContacts == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
        }
        const HaylenPhysics3DSimulation3DPlacedShape placedValue = Simulation3DClient::PlacedShape::toC(placed);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->collideContacts(self, &placedValue, &filterValue, hits, failure.getError());
        failure.check(code, kName, "collideContacts");
    }

    void queryPoint(haylen::math::Vec3 point, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) const {
        if (table->queryPoint == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
        }
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryPoint(self, haylen::core::ContractValues::toC(point), &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryPoint");
    }

    void querySphere(const Simulation3DClient::Sphere& sphere, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) const {
        if (table->querySphere == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
        }
        const HaylenPhysics3DSimulation3DSphere sphereValue = Simulation3DClient::Sphere::toC(sphere);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->querySphere(self, &sphereValue, &filterValue, bodies, failure.getError());
        failure.check(code, kName, "querySphere");
    }

    void queryBox(haylen::math::Box3D box, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) const {
        if (table->queryBox == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
        }
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryBox(self, haylen::core::ContractValues::toC(box), &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryBox");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPhysics3DSimulation3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::BodyType> : EnumTable<haylen::physics3d::Simulation3DClient::BodyType> {
    static constexpr std::array<Entry, 3> kNames{{{"static", Value::Static}, {"kinematic", Value::Kinematic}, {"dynamic", Value::Dynamic}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::MotionQuality> : EnumTable<haylen::physics3d::Simulation3DClient::MotionQuality> {
    static constexpr std::array<Entry, 2> kNames{{{"discrete", Value::Discrete}, {"linearCast", Value::LinearCast}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::CombineRule> : EnumTable<haylen::physics3d::Simulation3DClient::CombineRule> {
    static constexpr std::array<Entry, 4> kNames{{{"average", Value::Average}, {"minimum", Value::Minimum}, {"multiply", Value::Multiply}, {"maximum", Value::Maximum}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::BodyOwner> : EnumTable<haylen::physics3d::Simulation3DClient::BodyOwner> {
    static constexpr std::array<Entry, 4> kNames{{{"world", Value::World}, {"character", Value::Character}, {"vehicle", Value::Vehicle}, {"articulation", Value::Articulation}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::BodyVector> : EnumTable<haylen::physics3d::Simulation3DClient::BodyVector> {
    static constexpr std::array<Entry, 5> kNames{{{"linearVelocity", Value::LinearVelocity}, {"angularVelocity", Value::AngularVelocity}, {"centerOfMass", Value::CenterOfMass}, {"inertia", Value::Inertia}, {"worldCenter", Value::WorldCenter}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::BodyValue> : EnumTable<haylen::physics3d::Simulation3DClient::BodyValue> {
    static constexpr std::array<Entry, 8> kNames{{{"mass", Value::Mass}, {"linearDamping", Value::LinearDamping}, {"angularDamping", Value::AngularDamping}, {"gravityScale", Value::GravityScale}, {"maxLinearSpeed", Value::MaxLinearSpeed}, {"maxAngularSpeed", Value::MaxAngularSpeed}, {"friction", Value::Friction}, {"restitution", Value::Restitution}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::BodyFlag> : EnumTable<haylen::physics3d::Simulation3DClient::BodyFlag> {
    static constexpr std::array<Entry, 6> kNames{{{"sleepEnabled", Value::SleepEnabled}, {"awake", Value::Awake}, {"sensor", Value::Sensor}, {"collideWithStatic", Value::CollideWithStatic}, {"enhancedInternalEdgeRemoval", Value::EnhancedInternalEdgeRemoval}, {"enabled", Value::Enabled}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::PushKind> : EnumTable<haylen::physics3d::Simulation3DClient::PushKind> {
    static constexpr std::array<Entry, 4> kNames{{{"force", Value::Force}, {"impulse", Value::Impulse}, {"torque", Value::Torque}, {"angularImpulse", Value::AngularImpulse}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::BodyMaterial> : EnumTable<haylen::physics3d::Simulation3DClient::BodyMaterial> {
    static constexpr std::array<Entry, 2> kNames{{{"friction", Value::Friction}, {"restitution", Value::Restitution}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::JointType> : EnumTable<haylen::physics3d::Simulation3DClient::JointType> {
    static constexpr std::array<Entry, 12> kNames{{{"fixed", Value::Fixed}, {"point", Value::Point}, {"distance", Value::Distance}, {"hinge", Value::Hinge}, {"slider", Value::Slider}, {"cone", Value::Cone}, {"swingTwist", Value::SwingTwist}, {"sixDof", Value::SixDof}, {"path", Value::Path}, {"gear", Value::Gear}, {"rackAndPinion", Value::RackAndPinion}, {"pulley", Value::Pulley}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::JointAxis> : EnumTable<haylen::physics3d::Simulation3DClient::JointAxis> {
    static constexpr std::array<Entry, 6> kNames{{{"x", Value::X}, {"y", Value::Y}, {"z", Value::Z}, {"rotationX", Value::RotationX}, {"rotationY", Value::RotationY}, {"rotationZ", Value::RotationZ}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::AxisMode> : EnumTable<haylen::physics3d::Simulation3DClient::AxisMode> {
    static constexpr std::array<Entry, 3> kNames{{{"free", Value::Free}, {"limited", Value::Limited}, {"fixed", Value::Fixed}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::SpringMode> : EnumTable<haylen::physics3d::Simulation3DClient::SpringMode> {
    static constexpr std::array<Entry, 3> kNames{{{"frequency", Value::Frequency}, {"stiffness", Value::Stiffness}, {"acceleration", Value::Acceleration}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::MotorState> : EnumTable<haylen::physics3d::Simulation3DClient::MotorState> {
    static constexpr std::array<Entry, 3> kNames{{{"off", Value::Off}, {"velocity", Value::Velocity}, {"position", Value::Position}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::PathRotation> : EnumTable<haylen::physics3d::Simulation3DClient::PathRotation> {
    static constexpr std::array<Entry, 6> kNames{{{"free", Value::Free}, {"aroundTangent", Value::AroundTangent}, {"aroundNormal", Value::AroundNormal}, {"aroundBinormal", Value::AroundBinormal}, {"withPath", Value::WithPath}, {"fixed", Value::Fixed}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::JointValue> : EnumTable<haylen::physics3d::Simulation3DClient::JointValue> {
    static constexpr std::array<Entry, 10> kNames{{{"lower", Value::Lower}, {"upper", Value::Upper}, {"friction", Value::Friction}, {"halfConeAngle", Value::HalfConeAngle}, {"planeHalfConeAngle", Value::PlaneHalfConeAngle}, {"ratio", Value::Ratio}, {"angle", Value::Angle}, {"position", Value::Position}, {"length", Value::Length}, {"fraction", Value::Fraction}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::MotorSlot> : EnumTable<haylen::physics3d::Simulation3DClient::MotorSlot> {
    static constexpr std::array<Entry, 8> kNames{{{"main", Value::Main}, {"swing", Value::Swing}, {"x", Value::X}, {"y", Value::Y}, {"z", Value::Z}, {"rotationX", Value::RotationX}, {"rotationY", Value::RotationY}, {"rotationZ", Value::RotationZ}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::SplineKind> : EnumTable<haylen::physics3d::Simulation3DClient::SplineKind> {
    static constexpr std::array<Entry, 6> kNames{{{"linear", Value::Linear}, {"catmullRom", Value::CatmullRom}, {"quadraticBezier", Value::QuadraticBezier}, {"bezier", Value::Bezier}, {"bSpline", Value::BSpline}, {"nurbs", Value::Nurbs}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::Collect> : EnumTable<haylen::physics3d::Simulation3DClient::Collect> {
    static constexpr std::array<Entry, 2> kNames{{{"closest", Value::Closest}, {"any", Value::Any}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::SoftBodyValue> : EnumTable<haylen::physics3d::Simulation3DClient::SoftBodyValue> {
    static constexpr std::array<Entry, 8> kNames{{{"pressure", Value::Pressure}, {"linearDamping", Value::LinearDamping}, {"maxLinearSpeed", Value::MaxLinearSpeed}, {"gravityScale", Value::GravityScale}, {"friction", Value::Friction}, {"restitution", Value::Restitution}, {"vertexRadius", Value::VertexRadius}, {"volume", Value::Volume}}};
};

template <> struct EnumNames<haylen::physics3d::Simulation3DClient::VertexData> : EnumTable<haylen::physics3d::Simulation3DClient::VertexData> {
    static constexpr std::array<Entry, 3> kNames{{{"position", Value::Position}, {"velocity", Value::Velocity}, {"normal", Value::Normal}}};
};

} // namespace haylen::core
