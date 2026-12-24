// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `6a7761080081b96d8c2587dee220125b84391f1c3ea05ef9d55070a3e3aacf30`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the interface `haylen.physics2d.Simulation2D`, which calls the table of its provider. The simulation of one 2D world, which a backend makes, in the world units of the settings of the world. The world checks every value before it reaches the simulation and calls it on the thread that steps the world, so a simulation trusts its input and needs no lock of its own, except the casts of rays, `findBodies` and `castLine`, which the threads of a batch of rays and of the senses run side by side while nothing changes the simulation. A body, a joint and a part are handles that name them while they live and never name what comes after them.
class Simulation2DClient final {
  public:
    // How a body moves.
    enum class BodyType : std::uint32_t {
        Static,
        Kinematic,
        Dynamic,
    };

    // A number of a body, which the world reads and sets.
    enum class BodyValue : std::uint32_t {
        AngularVelocity,
        LinearDamping,
        AngularDamping,
        GravityScale,
        ContinuousThreshold,
        SleepVelocity,
    };

    // A vector of a body, of which the world sets only the linear velocity.
    enum class BodyVector : std::uint32_t {
        LinearVelocity,
        WorldCenter,
    };

    // A switch of a body.
    enum class BodyFlag : std::uint32_t {
        Bullet,
        Awake,
        SleepEnabled,
        Enabled,
    };

    // A push that lasts the next step, or one that changes the velocity at once.
    enum class PushKind : std::uint32_t {
        Force,
        Impulse,
    };

    // What a joint keeps between its bodies.
    enum class JointType : std::uint32_t {
        Fixed,
        Distance,
        Hinge,
        Slider,
        Wheel,
        Target,
        Motor,
        Filter,
    };

    // What the motor of a joint drives.
    enum class MotorState : std::uint32_t {
        Off,
        Velocity,
        Position,
    };

    // A number of a joint in world units, which the world checked the joint to have. The world sets only the break limits, the rest length and the angular offset.
    enum class JointValue : std::uint32_t {
        LinearSeparation,
        AngularSeparation,
        BreakForce,
        BreakTorque,
        Angle,
        Position,
        Length,
        Lower,
        Upper,
        RestLength,
        MotorForce,
        MotorTorque,
        AngularOffset,
    };

    // A point or a vector of a joint in world units. The world sets only the target of a target joint and the linear offset of a motor joint.
    enum class JointVector : std::uint32_t {
        Point,
        SecondPoint,
        Target,
        LinearOffset,
    };

    // A kind of the events of the last step.
    enum class Event : std::uint32_t {
        ContactBegin,
        ContactEnd,
        ContactHit,
        SensorBegin,
        SensorEnd,
    };

    // Which hit of a cast to return.
    enum class Collect : std::uint32_t {
        Closest,
        Any,
    };

    // Whether the points of a part are in the space of its body or in the world.
    enum class Space : std::uint32_t {
        Body,
        World,
    };

    // The kind of one piece of the shape of a body.
    enum class PartKind : std::uint32_t {
        Circle,
        Capsule,
        Segment,
        Polygon,
        ChainSegment,
    };

    // The settings of a world, in world units, where a negative speed keeps the speed that the backend chooses.
    struct Settings {
        haylen::math::Vec2 gravity{};
        float pixelsPerMeter{};
        std::int32_t subSteps{};
        std::int32_t threads{};
        bool continuous{};
        bool sleepEnabled{};
        bool interpolate{};
        float contactHertz{};
        float contactDampingRatio{};
        float contactPushSpeed{};
        float maxLinearSpeed{};
        float restitutionThreshold{};
        float hitThreshold{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DSettings toC(const Settings& value) noexcept {
            HaylenPhysics2DSimulation2DSettings result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_SETTINGS_TYPE;
            result.header.next = value.next;
            result.gravity = haylen::core::ContractValues::toC(value.gravity);
            result.pixelsPerMeter = value.pixelsPerMeter;
            result.subSteps = value.subSteps;
            result.threads = value.threads;
            result.continuous = value.continuous;
            result.sleepEnabled = value.sleepEnabled;
            result.interpolate = value.interpolate;
            result.contactHertz = value.contactHertz;
            result.contactDampingRatio = value.contactDampingRatio;
            result.contactPushSpeed = value.contactPushSpeed;
            result.maxLinearSpeed = value.maxLinearSpeed;
            result.restitutionThreshold = value.restitutionThreshold;
            result.hitThreshold = value.hitThreshold;
            return result;
        }
        [[nodiscard]] static Settings fromC(const HaylenPhysics2DSimulation2DSettings& value) noexcept {
            Settings result;
            result.gravity = haylen::core::ContractValues::fromC(value.gravity);
            result.pixelsPerMeter = value.pixelsPerMeter;
            result.subSteps = value.subSteps;
            result.threads = value.threads;
            result.continuous = value.continuous;
            result.sleepEnabled = value.sleepEnabled;
            result.interpolate = value.interpolate;
            result.contactHertz = value.contactHertz;
            result.contactDampingRatio = value.contactDampingRatio;
            result.contactPushSpeed = value.contactPushSpeed;
            result.maxLinearSpeed = value.maxLinearSpeed;
            result.restitutionThreshold = value.restitutionThreshold;
            result.hitThreshold = value.hitThreshold;
            result.next = value.header.next;
            return result;
        }
    };

    // What a world holds and how long its last step took.
    struct Stats {
        std::int32_t bodies{};
        std::int32_t activeBodies{};
        std::int32_t shapes{};
        std::int32_t contacts{};
        std::int32_t joints{};
        std::int32_t islands{};
        float stepMilliseconds{};
        float collideMilliseconds{};
        float solveMilliseconds{};
        float continuousMilliseconds{};
        float sleepMilliseconds{};
        float hookMilliseconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DStats toC(const Stats& value) noexcept {
            HaylenPhysics2DSimulation2DStats result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_STATS_TYPE;
            result.header.next = value.next;
            result.bodies = value.bodies;
            result.activeBodies = value.activeBodies;
            result.shapes = value.shapes;
            result.contacts = value.contacts;
            result.joints = value.joints;
            result.islands = value.islands;
            result.stepMilliseconds = value.stepMilliseconds;
            result.collideMilliseconds = value.collideMilliseconds;
            result.solveMilliseconds = value.solveMilliseconds;
            result.continuousMilliseconds = value.continuousMilliseconds;
            result.sleepMilliseconds = value.sleepMilliseconds;
            result.hookMilliseconds = value.hookMilliseconds;
            return result;
        }
        [[nodiscard]] static Stats fromC(const HaylenPhysics2DSimulation2DStats& value) noexcept {
            Stats result;
            result.bodies = value.bodies;
            result.activeBodies = value.activeBodies;
            result.shapes = value.shapes;
            result.contacts = value.contacts;
            result.joints = value.joints;
            result.islands = value.islands;
            result.stepMilliseconds = value.stepMilliseconds;
            result.collideMilliseconds = value.collideMilliseconds;
            result.solveMilliseconds = value.solveMilliseconds;
            result.continuousMilliseconds = value.continuousMilliseconds;
            result.sleepMilliseconds = value.sleepMilliseconds;
            result.hookMilliseconds = value.hookMilliseconds;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a body stands.
    struct BodyTransform {
        haylen::math::Vec2 position{};
        float rotation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DBodyTransform toC(const BodyTransform& value) noexcept {
            HaylenPhysics2DSimulation2DBodyTransform result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            return result;
        }
        [[nodiscard]] static BodyTransform fromC(const HaylenPhysics2DSimulation2DBodyTransform& value) noexcept {
            BodyTransform result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.next = value.header.next;
            return result;
        }
    };

    // The events that the parts of a body report after each step.
    struct Events {
        bool contact{};
        bool hit{};
        bool sensor{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DEvents toC(const Events& value) noexcept {
            HaylenPhysics2DSimulation2DEvents result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_EVENTS_TYPE;
            result.header.next = value.next;
            result.contact = value.contact;
            result.hit = value.hit;
            result.sensor = value.sensor;
            return result;
        }
        [[nodiscard]] static Events fromC(const HaylenPhysics2DSimulation2DEvents& value) noexcept {
            Events result;
            result.contact = value.contact;
            result.hit = value.hit;
            result.sensor = value.sensor;
            result.next = value.header.next;
            return result;
        }
    };

    // The motions that a body never makes.
    struct MotionLocks {
        bool x{};
        bool y{};
        bool rotation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DMotionLocks toC(const MotionLocks& value) noexcept {
            HaylenPhysics2DSimulation2DMotionLocks result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_MOTION_LOCKS_TYPE;
            result.header.next = value.next;
            result.x = value.x;
            result.y = value.y;
            result.rotation = value.rotation;
            return result;
        }
        [[nodiscard]] static MotionLocks fromC(const HaylenPhysics2DSimulation2DMotionLocks& value) noexcept {
            MotionLocks result;
            result.x = value.x;
            result.y = value.y;
            result.rotation = value.rotation;
            result.next = value.header.next;
            return result;
        }
    };

    // The mass of a body.
    struct MassData {
        float mass{};
        haylen::math::Vec2 centerOfMass{};
        float inertia{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DMassData toC(const MassData& value) noexcept {
            HaylenPhysics2DSimulation2DMassData result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_MASS_DATA_TYPE;
            result.header.next = value.next;
            result.mass = value.mass;
            result.centerOfMass = haylen::core::ContractValues::toC(value.centerOfMass);
            result.inertia = value.inertia;
            return result;
        }
        [[nodiscard]] static MassData fromC(const HaylenPhysics2DSimulation2DMassData& value) noexcept {
            MassData result;
            result.mass = value.mass;
            result.centerOfMass = haylen::core::ContractValues::fromC(value.centerOfMass);
            result.inertia = value.inertia;
            result.next = value.header.next;
            return result;
        }
    };

    // The material of the parts of a body.
    struct Material {
        float density{};
        float friction{};
        float restitution{};
        float rollingResistance{};
        float tangentSpeed{};
        haylen::math::Vec2 oneWay{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DMaterial toC(const Material& value) noexcept {
            HaylenPhysics2DSimulation2DMaterial result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_MATERIAL_TYPE;
            result.header.next = value.next;
            result.density = value.density;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.rollingResistance = value.rollingResistance;
            result.tangentSpeed = value.tangentSpeed;
            result.oneWay = haylen::core::ContractValues::toC(value.oneWay);
            return result;
        }
        [[nodiscard]] static Material fromC(const HaylenPhysics2DSimulation2DMaterial& value) noexcept {
            Material result;
            result.density = value.density;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.rollingResistance = value.rollingResistance;
            result.tangentSpeed = value.tangentSpeed;
            result.oneWay = haylen::core::ContractValues::fromC(value.oneWay);
            result.next = value.header.next;
            return result;
        }
    };

    // Which parts touch each other.
    struct Filter {
        std::uint32_t category{};
        std::uint32_t mask{};
        std::int32_t group{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DFilter toC(const Filter& value) noexcept {
            HaylenPhysics2DSimulation2DFilter result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_FILTER_TYPE;
            result.header.next = value.next;
            result.category = value.category;
            result.mask = value.mask;
            result.group = value.group;
            return result;
        }
        [[nodiscard]] static Filter fromC(const HaylenPhysics2DSimulation2DFilter& value) noexcept {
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
        Simulation2DClient::BodyType type{};
        HaylenHandle shape{};
        Simulation2DClient::Material material{};
        Simulation2DClient::Filter filter{};
        bool sensor{};
        Simulation2DClient::Events events{};
        haylen::math::Vec2 position{};
        float rotation{};
        haylen::math::Vec2 linearVelocity{};
        float angularVelocity{};
        float linearDamping{};
        float angularDamping{};
        float gravityScale{};
        Simulation2DClient::MotionLocks locks{};
        bool bullet{};
        float continuousThreshold{};
        bool fastRotation{};
        bool sleepEnabled{};
        float sleepVelocity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DBodyOptions toC(const BodyOptions& value) noexcept {
            HaylenPhysics2DSimulation2DBodyOptions result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_BODY_OPTIONS_TYPE;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.shape = value.shape;
            result.material = Simulation2DClient::Material::toC(value.material);
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            result.sensor = value.sensor;
            result.events = Simulation2DClient::Events::toC(value.events);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.linearVelocity = haylen::core::ContractValues::toC(value.linearVelocity);
            result.angularVelocity = value.angularVelocity;
            result.linearDamping = value.linearDamping;
            result.angularDamping = value.angularDamping;
            result.gravityScale = value.gravityScale;
            result.locks = Simulation2DClient::MotionLocks::toC(value.locks);
            result.bullet = value.bullet;
            result.continuousThreshold = value.continuousThreshold;
            result.fastRotation = value.fastRotation;
            result.sleepEnabled = value.sleepEnabled;
            result.sleepVelocity = value.sleepVelocity;
            return result;
        }
        [[nodiscard]] static BodyOptions fromC(const HaylenPhysics2DSimulation2DBodyOptions& value) noexcept {
            BodyOptions result;
            result.type = static_cast<Simulation2DClient::BodyType>(value.type);
            result.shape = value.shape;
            result.material = Simulation2DClient::Material::fromC(value.material);
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.sensor = value.sensor;
            result.events = Simulation2DClient::Events::fromC(value.events);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.linearVelocity = haylen::core::ContractValues::fromC(value.linearVelocity);
            result.angularVelocity = value.angularVelocity;
            result.linearDamping = value.linearDamping;
            result.angularDamping = value.angularDamping;
            result.gravityScale = value.gravityScale;
            result.locks = Simulation2DClient::MotionLocks::fromC(value.locks);
            result.bullet = value.bullet;
            result.continuousThreshold = value.continuousThreshold;
            result.fastRotation = value.fastRotation;
            result.sleepEnabled = value.sleepEnabled;
            result.sleepVelocity = value.sleepVelocity;
            result.next = value.header.next;
            return result;
        }
    };

    // The shape of a body with the material, filter, sensor flag and events that every part shares unless a child of a compound gives its own.
    struct BodyShape {
        HaylenHandle shape{};
        Simulation2DClient::Material material{};
        Simulation2DClient::Filter filter{};
        bool sensor{};
        Simulation2DClient::Events events{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DBodyShape toC(const BodyShape& value) noexcept {
            HaylenPhysics2DSimulation2DBodyShape result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_BODY_SHAPE_TYPE;
            result.header.next = value.next;
            result.shape = value.shape;
            result.material = Simulation2DClient::Material::toC(value.material);
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            result.sensor = value.sensor;
            result.events = Simulation2DClient::Events::toC(value.events);
            return result;
        }
        [[nodiscard]] static BodyShape fromC(const HaylenPhysics2DSimulation2DBodyShape& value) noexcept {
            BodyShape result;
            result.shape = value.shape;
            result.material = Simulation2DClient::Material::fromC(value.material);
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.sensor = value.sensor;
            result.events = Simulation2DClient::Events::fromC(value.events);
            result.next = value.header.next;
            return result;
        }
    };

    // A force or an impulse on a body.
    struct Push {
        Simulation2DClient::PushKind kind{};
        haylen::math::Vec2 value{};
        haylen::math::Vec2 point{};
        bool hasPoint{};
        bool wake{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DPush toC(const Push& value) noexcept {
            HaylenPhysics2DSimulation2DPush result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_PUSH_TYPE;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.value = haylen::core::ContractValues::toC(value.value);
            result.point = haylen::core::ContractValues::toC(value.point);
            result.hasPoint = value.hasPoint;
            result.wake = value.wake;
            return result;
        }
        [[nodiscard]] static Push fromC(const HaylenPhysics2DSimulation2DPush& value) noexcept {
            Push result;
            result.kind = static_cast<Simulation2DClient::PushKind>(value.kind);
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.hasPoint = value.hasPoint;
            result.wake = value.wake;
            result.next = value.header.next;
            return result;
        }
    };

    // A torque or an angular impulse on a body.
    struct Turn {
        Simulation2DClient::PushKind kind{};
        float value{};
        bool wake{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DTurn toC(const Turn& value) noexcept {
            HaylenPhysics2DSimulation2DTurn result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_TURN_TYPE;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.value = value.value;
            result.wake = value.wake;
            return result;
        }
        [[nodiscard]] static Turn fromC(const HaylenPhysics2DSimulation2DTurn& value) noexcept {
            Turn result;
            result.kind = static_cast<Simulation2DClient::PushKind>(value.kind);
            result.value = value.value;
            result.wake = value.wake;
            result.next = value.header.next;
            return result;
        }
    };

    // The air that passes a part.
    struct Wind {
        haylen::math::Vec2 wind{};
        float drag{};
        float lift{};
        bool wake{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DWind toC(const Wind& value) noexcept {
            HaylenPhysics2DSimulation2DWind result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_WIND_TYPE;
            result.header.next = value.next;
            result.wind = haylen::core::ContractValues::toC(value.wind);
            result.drag = value.drag;
            result.lift = value.lift;
            result.wake = value.wake;
            return result;
        }
        [[nodiscard]] static Wind fromC(const HaylenPhysics2DSimulation2DWind& value) noexcept {
            Wind result;
            result.wind = haylen::core::ContractValues::fromC(value.wind);
            result.drag = value.drag;
            result.lift = value.lift;
            result.wake = value.wake;
            result.next = value.header.next;
            return result;
        }
    };

    // The load that a joint holds.
    struct Load {
        float force{};
        float torque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DLoad toC(const Load& value) noexcept {
            HaylenPhysics2DSimulation2DLoad result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_LOAD_TYPE;
            result.header.next = value.next;
            result.force = value.force;
            result.torque = value.torque;
            return result;
        }
        [[nodiscard]] static Load fromC(const HaylenPhysics2DSimulation2DLoad& value) noexcept {
            Load result;
            result.force = value.force;
            result.torque = value.torque;
            result.next = value.header.next;
            return result;
        }
    };

    // A joint that the last step destroyed because its load passed its break limits.
    struct Break {
        HaylenHandle joint{};
        HaylenHandle first{};
        HaylenHandle second{};
        Simulation2DClient::Load load{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DBreak toC(const Break& value) noexcept {
            HaylenPhysics2DSimulation2DBreak result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_BREAK_TYPE;
            result.header.next = value.next;
            result.joint = value.joint;
            result.first = value.first;
            result.second = value.second;
            result.load = Simulation2DClient::Load::toC(value.load);
            return result;
        }
        [[nodiscard]] static Break fromC(const HaylenPhysics2DSimulation2DBreak& value) noexcept {
            Break result;
            result.joint = value.joint;
            result.first = value.first;
            result.second = value.second;
            result.load = Simulation2DClient::Load::fromC(value.load);
            result.next = value.header.next;
            return result;
        }
    };

    // A body that the last step moved.
    struct Move {
        HaylenHandle body{};
        Simulation2DClient::BodyTransform transform{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DMove toC(const Move& value) noexcept {
            HaylenPhysics2DSimulation2DMove result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_MOVE_TYPE;
            result.header.next = value.next;
            result.body = value.body;
            result.transform = Simulation2DClient::BodyTransform::toC(value.transform);
            return result;
        }
        [[nodiscard]] static Move fromC(const HaylenPhysics2DSimulation2DMove& value) noexcept {
            Move result;
            result.body = value.body;
            result.transform = Simulation2DClient::BodyTransform::fromC(value.transform);
            result.next = value.header.next;
            return result;
        }
    };

    // One body of a list.
    struct BodyEntry {
        HaylenHandle body{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DBodyEntry toC(const BodyEntry& value) noexcept {
            HaylenPhysics2DSimulation2DBodyEntry result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_BODY_ENTRY_TYPE;
            result.header.next = value.next;
            result.body = value.body;
            return result;
        }
        [[nodiscard]] static BodyEntry fromC(const HaylenPhysics2DSimulation2DBodyEntry& value) noexcept {
            BodyEntry result;
            result.body = value.body;
            result.next = value.header.next;
            return result;
        }
    };

    // One joint of a list.
    struct JointEntry {
        HaylenHandle joint{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DJointEntry toC(const JointEntry& value) noexcept {
            HaylenPhysics2DSimulation2DJointEntry result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_ENTRY_TYPE;
            result.header.next = value.next;
            result.joint = value.joint;
            return result;
        }
        [[nodiscard]] static JointEntry fromC(const HaylenPhysics2DSimulation2DJointEntry& value) noexcept {
            JointEntry result;
            result.joint = value.joint;
            result.next = value.header.next;
            return result;
        }
    };

    // The bodies of a joint.
    struct JointBodies {
        HaylenHandle first{};
        HaylenHandle second{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DJointBodies toC(const JointBodies& value) noexcept {
            HaylenPhysics2DSimulation2DJointBodies result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_BODIES_TYPE;
            result.header.next = value.next;
            result.first = value.first;
            result.second = value.second;
            return result;
        }
        [[nodiscard]] static JointBodies fromC(const HaylenPhysics2DSimulation2DJointBodies& value) noexcept {
            JointBodies result;
            result.first = value.first;
            result.second = value.second;
            result.next = value.header.next;
            return result;
        }
    };

    // One outline of the parts of a body, in the world.
    struct Outline {
        std::span<const HaylenVec2> points{};
        bool closed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DOutline toC(const Outline& value) noexcept {
            HaylenPhysics2DSimulation2DOutline result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_OUTLINE_TYPE;
            result.header.next = value.next;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.closed = value.closed;
            return result;
        }
        [[nodiscard]] static Outline fromC(const HaylenPhysics2DSimulation2DOutline& value) noexcept {
            Outline result;
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.closed = value.closed;
            result.next = value.header.next;
            return result;
        }
    };

    // A part of a body: the center of a circle, the two centers of a capsule, the ends of a segment or of a segment of a chain, or the corners of a convex polygon with the normals of its sides, and its radius, which rounds the corners of a polygon too. The bounds are always in the world.
    struct Part {
        HaylenHandle id{};
        HaylenHandle body{};
        Simulation2DClient::PartKind kind{};
        std::span<const HaylenVec2> points{};
        std::span<const HaylenVec2> normals{};
        float radius{};
        std::int32_t child{};
        Simulation2DClient::Filter filter{};
        bool sensor{};
        haylen::math::Rect2D bounds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DPart toC(const Part& value) noexcept {
            HaylenPhysics2DSimulation2DPart result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_PART_TYPE;
            result.header.next = value.next;
            result.id = value.id;
            result.body = value.body;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.normals = value.normals.data();
            result.normalsCount = value.normals.size();
            result.radius = value.radius;
            result.child = value.child;
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            result.sensor = value.sensor;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            return result;
        }
        [[nodiscard]] static Part fromC(const HaylenPhysics2DSimulation2DPart& value) noexcept {
            Part result;
            result.id = value.id;
            result.body = value.body;
            result.kind = static_cast<Simulation2DClient::PartKind>(value.kind);
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.normals = value.normalsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.normals, value.normalsCount);
            result.radius = value.radius;
            result.child = value.child;
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.sensor = value.sensor;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.next = value.header.next;
            return result;
        }
    };

    // The point of the solid parts of a body closest to a point.
    struct ClosestPoint {
        bool found{};
        haylen::math::Vec2 point{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DClosestPoint toC(const ClosestPoint& value) noexcept {
            HaylenPhysics2DSimulation2DClosestPoint result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_CLOSEST_POINT_TYPE;
            result.header.next = value.next;
            result.found = value.found;
            result.point = haylen::core::ContractValues::toC(value.point);
            return result;
        }
        [[nodiscard]] static ClosestPoint fromC(const HaylenPhysics2DSimulation2DClosestPoint& value) noexcept {
            ClosestPoint result;
            result.found = value.found;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.next = value.header.next;
            return result;
        }
    };

    // A soft spring.
    struct Spring {
        float frequency{};
        float damping{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DSpring toC(const Spring& value) noexcept {
            HaylenPhysics2DSimulation2DSpring result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_SPRING_TYPE;
            result.header.next = value.next;
            result.frequency = value.frequency;
            result.damping = value.damping;
            return result;
        }
        [[nodiscard]] static Spring fromC(const HaylenPhysics2DSimulation2DSpring& value) noexcept {
            Spring result;
            result.frequency = value.frequency;
            result.damping = value.damping;
            result.next = value.header.next;
            return result;
        }
    };

    // The motor of a joint.
    struct Motor {
        Simulation2DClient::MotorState state{};
        float targetVelocity{};
        float targetPosition{};
        float maxForce{};
        float maxTorque{};
        Simulation2DClient::Spring spring{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DMotor toC(const Motor& value) noexcept {
            HaylenPhysics2DSimulation2DMotor result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_MOTOR_TYPE;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.targetVelocity = value.targetVelocity;
            result.targetPosition = value.targetPosition;
            result.maxForce = value.maxForce;
            result.maxTorque = value.maxTorque;
            result.spring = Simulation2DClient::Spring::toC(value.spring);
            return result;
        }
        [[nodiscard]] static Motor fromC(const HaylenPhysics2DSimulation2DMotor& value) noexcept {
            Motor result;
            result.state = static_cast<Simulation2DClient::MotorState>(value.state);
            result.targetVelocity = value.targetVelocity;
            result.targetPosition = value.targetPosition;
            result.maxForce = value.maxForce;
            result.maxTorque = value.maxTorque;
            result.spring = Simulation2DClient::Spring::fromC(value.spring);
            result.next = value.header.next;
            return result;
        }
    };

    // A new joint between two bodies, or between a body and the world, whose chain carries the structs that a backend of a plugin reads while it makes the joint.
    struct JointOptions {
        Simulation2DClient::JointType type{};
        HaylenHandle first{};
        HaylenHandle second{};
        haylen::math::Vec2 point{};
        haylen::math::Vec2 secondPoint{};
        bool hasSecondPoint{};
        haylen::math::Vec2 axis{};
        float lower{};
        float upper{};
        Simulation2DClient::Motor motor{};
        Simulation2DClient::Spring spring{};
        float restLength{};
        bool collideConnected{};
        float breakForce{};
        float breakTorque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DJointOptions toC(const JointOptions& value) noexcept {
            HaylenPhysics2DSimulation2DJointOptions result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_OPTIONS_TYPE;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.first = value.first;
            result.second = value.second;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.secondPoint = haylen::core::ContractValues::toC(value.secondPoint);
            result.hasSecondPoint = value.hasSecondPoint;
            result.axis = haylen::core::ContractValues::toC(value.axis);
            result.lower = value.lower;
            result.upper = value.upper;
            result.motor = Simulation2DClient::Motor::toC(value.motor);
            result.spring = Simulation2DClient::Spring::toC(value.spring);
            result.restLength = value.restLength;
            result.collideConnected = value.collideConnected;
            result.breakForce = value.breakForce;
            result.breakTorque = value.breakTorque;
            return result;
        }
        [[nodiscard]] static JointOptions fromC(const HaylenPhysics2DSimulation2DJointOptions& value) noexcept {
            JointOptions result;
            result.type = static_cast<Simulation2DClient::JointType>(value.type);
            result.first = value.first;
            result.second = value.second;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.secondPoint = haylen::core::ContractValues::fromC(value.secondPoint);
            result.hasSecondPoint = value.hasSecondPoint;
            result.axis = haylen::core::ContractValues::fromC(value.axis);
            result.lower = value.lower;
            result.upper = value.upper;
            result.motor = Simulation2DClient::Motor::fromC(value.motor);
            result.spring = Simulation2DClient::Spring::fromC(value.spring);
            result.restLength = value.restLength;
            result.collideConnected = value.collideConnected;
            result.breakForce = value.breakForce;
            result.breakTorque = value.breakTorque;
            result.next = value.header.next;
            return result;
        }
    };

    // The capsule of a new character around its kinematic body, which the character checked.
    struct CharacterOptions {
        haylen::math::Vec2 position{};
        float radius{};
        float height{};
        float maxSlopeAngle{};
        float stepHeight{};
        float floorDistance{};
        float strength{};
        Simulation2DClient::Filter filter{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DCharacterOptions toC(const CharacterOptions& value) noexcept {
            HaylenPhysics2DSimulation2DCharacterOptions result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_CHARACTER_OPTIONS_TYPE;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.radius = value.radius;
            result.height = value.height;
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.stepHeight = value.stepHeight;
            result.floorDistance = value.floorDistance;
            result.strength = value.strength;
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            return result;
        }
        [[nodiscard]] static CharacterOptions fromC(const HaylenPhysics2DSimulation2DCharacterOptions& value) noexcept {
            CharacterOptions result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.radius = value.radius;
            result.height = value.height;
            result.maxSlopeAngle = value.maxSlopeAngle;
            result.stepHeight = value.stepHeight;
            result.floorDistance = value.floorDistance;
            result.strength = value.strength;
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.next = value.header.next;
            return result;
        }
    };

    // A ray of a cast.
    struct Ray {
        haylen::math::Vec2 origin{};
        haylen::math::Vec2 direction{};
        float length{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DRay toC(const Ray& value) noexcept {
            HaylenPhysics2DSimulation2DRay result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_RAY_TYPE;
            result.header.next = value.next;
            result.origin = haylen::core::ContractValues::toC(value.origin);
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.length = value.length;
            return result;
        }
        [[nodiscard]] static Ray fromC(const HaylenPhysics2DSimulation2DRay& value) noexcept {
            Ray result;
            result.origin = haylen::core::ContractValues::fromC(value.origin);
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.length = value.length;
            result.next = value.header.next;
            return result;
        }
    };

    // The filter of a query.
    struct QueryFilter {
        std::uint32_t mask{};
        bool sensors{};
        std::span<const HaylenHandle> ignored{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DQueryFilter toC(const QueryFilter& value) noexcept {
            HaylenPhysics2DSimulation2DQueryFilter result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE;
            result.header.next = value.next;
            result.mask = value.mask;
            result.sensors = value.sensors;
            result.ignored = value.ignored.data();
            result.ignoredCount = value.ignored.size();
            return result;
        }
        [[nodiscard]] static QueryFilter fromC(const HaylenPhysics2DSimulation2DQueryFilter& value) noexcept {
            QueryFilter result;
            result.mask = value.mask;
            result.sensors = value.sensors;
            result.ignored = value.ignoredCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.ignored, value.ignoredCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A hit of a cast and how far along the cast it lies.
    struct Hit {
        bool found{};
        HaylenHandle body{};
        std::int32_t child{};
        haylen::math::Vec2 point{};
        haylen::math::Vec2 normal{};
        float distance{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DHit toC(const Hit& value) noexcept {
            HaylenPhysics2DSimulation2DHit result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_HIT_TYPE;
            result.header.next = value.next;
            result.found = value.found;
            result.body = value.body;
            result.child = value.child;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.distance = value.distance;
            return result;
        }
        [[nodiscard]] static Hit fromC(const HaylenPhysics2DSimulation2DHit& value) noexcept {
            Hit result;
            result.found = value.found;
            result.body = value.body;
            result.child = value.child;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.distance = value.distance;
            result.next = value.header.next;
            return result;
        }
    };

    // A shape that moves from where it starts.
    struct ShapeCast {
        HaylenHandle shape{};
        Simulation2DClient::BodyTransform start{};
        haylen::math::Vec2 motion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DShapeCast toC(const ShapeCast& value) noexcept {
            HaylenPhysics2DSimulation2DShapeCast result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_SHAPE_CAST_TYPE;
            result.header.next = value.next;
            result.shape = value.shape;
            result.start = Simulation2DClient::BodyTransform::toC(value.start);
            result.motion = haylen::core::ContractValues::toC(value.motion);
            return result;
        }
        [[nodiscard]] static ShapeCast fromC(const HaylenPhysics2DSimulation2DShapeCast& value) noexcept {
            ShapeCast result;
            result.shape = value.shape;
            result.start = Simulation2DClient::BodyTransform::fromC(value.start);
            result.motion = haylen::core::ContractValues::fromC(value.motion);
            result.next = value.header.next;
            return result;
        }
    };

    // A circle of a query.
    struct Circle {
        haylen::math::Vec2 center{};
        float radius{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DCircle toC(const Circle& value) noexcept {
            HaylenPhysics2DSimulation2DCircle result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_CIRCLE_TYPE;
            result.header.next = value.next;
            result.center = haylen::core::ContractValues::toC(value.center);
            result.radius = value.radius;
            return result;
        }
        [[nodiscard]] static Circle fromC(const HaylenPhysics2DSimulation2DCircle& value) noexcept {
            Circle result;
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.radius = value.radius;
            result.next = value.header.next;
            return result;
        }
    };

    // A search for the bodies near a point, as the senses look.
    struct Search {
        haylen::math::Vec2 center{};
        float reach{};
        std::uint32_t mask{};
        HaylenHandle searcher{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DSearch toC(const Search& value) noexcept {
            HaylenPhysics2DSimulation2DSearch result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_SEARCH_TYPE;
            result.header.next = value.next;
            result.center = haylen::core::ContractValues::toC(value.center);
            result.reach = value.reach;
            result.mask = value.mask;
            result.searcher = value.searcher;
            return result;
        }
        [[nodiscard]] static Search fromC(const HaylenPhysics2DSimulation2DSearch& value) noexcept {
            Search result;
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.reach = value.reach;
            result.mask = value.mask;
            result.searcher = value.searcher;
            result.next = value.header.next;
            return result;
        }
    };

    // A body near a point that a search found.
    struct Nearby {
        HaylenHandle body{};
        haylen::math::Vec2 point{};
        std::uint32_t category{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DNearby toC(const Nearby& value) noexcept {
            HaylenPhysics2DSimulation2DNearby result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_NEARBY_TYPE;
            result.header.next = value.next;
            result.body = value.body;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.category = value.category;
            return result;
        }
        [[nodiscard]] static Nearby fromC(const HaylenPhysics2DSimulation2DNearby& value) noexcept {
            Nearby result;
            result.body = value.body;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.category = value.category;
            result.next = value.header.next;
            return result;
        }
    };

    // A line of sight between two points.
    struct Line {
        haylen::math::Vec2 from{};
        haylen::math::Vec2 to{};
        std::uint32_t mask{};
        HaylenHandle skipped{};
        HaylenHandle alsoSkipped{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DSimulation2DLine toC(const Line& value) noexcept {
            HaylenPhysics2DSimulation2DLine result{};
            result.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_LINE_TYPE;
            result.header.next = value.next;
            result.from = haylen::core::ContractValues::toC(value.from);
            result.to = haylen::core::ContractValues::toC(value.to);
            result.mask = value.mask;
            result.skipped = value.skipped;
            result.alsoSkipped = value.alsoSkipped;
            return result;
        }
        [[nodiscard]] static Line fromC(const HaylenPhysics2DSimulation2DLine& value) noexcept {
            Line result;
            result.from = haylen::core::ContractValues::fromC(value.from);
            result.to = haylen::core::ContractValues::fromC(value.to);
            result.mask = value.mask;
            result.skipped = value.skipped;
            result.alsoSkipped = value.alsoSkipped;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Simulation2D";

    Simulation2DClient() = default;
    explicit Simulation2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DSimulation2DTable*>(object.table)), self(object.self) {}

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
        if (table->readJointBreaks == nullptr) {
            return "the function \"readJointBreaks\"";
        }
        if (table->readMoves == nullptr) {
            return "the function \"readMoves\"";
        }
        if (table->setContactFilter == nullptr) {
            return "the function \"setContactFilter\"";
        }
        if (table->configure == nullptr) {
            return "the function \"configure\"";
        }
        if (table->getSettings == nullptr) {
            return "the function \"getSettings\"";
        }
        if (table->wakeAll == nullptr) {
            return "the function \"wakeAll\"";
        }
        if (table->getStats == nullptr) {
            return "the function \"getStats\"";
        }
        if (table->getActiveBodyCount == nullptr) {
            return "the function \"getActiveBodyCount\"";
        }
        if (table->drawDebug == nullptr) {
            return "the function \"drawDebug\"";
        }
        if (table->computeStateHash == nullptr) {
            return "the function \"computeStateHash\"";
        }
        if (table->saveState == nullptr) {
            return "the function \"saveState\"";
        }
        if (table->restoreState == nullptr) {
            return "the function \"restoreState\"";
        }
        if (table->computeLayoutHash == nullptr) {
            return "the function \"computeLayoutHash\"";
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
        if (table->getBodyVector == nullptr) {
            return "the function \"getBodyVector\"";
        }
        if (table->setBodyLinearVelocity == nullptr) {
            return "the function \"setBodyLinearVelocity\"";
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
        if (table->hasFastRotation == nullptr) {
            return "the function \"hasFastRotation\"";
        }
        if (table->getMotionLocks == nullptr) {
            return "the function \"getMotionLocks\"";
        }
        if (table->setMotionLocks == nullptr) {
            return "the function \"setMotionLocks\"";
        }
        if (table->getMassData == nullptr) {
            return "the function \"getMassData\"";
        }
        if (table->setMassData == nullptr) {
            return "the function \"setMassData\"";
        }
        if (table->resetMass == nullptr) {
            return "the function \"resetMass\"";
        }
        if (table->getVelocityAt == nullptr) {
            return "the function \"getVelocityAt\"";
        }
        if (table->pushBody == nullptr) {
            return "the function \"pushBody\"";
        }
        if (table->turnBody == nullptr) {
            return "the function \"turnBody\"";
        }
        if (table->setDroppingThrough == nullptr) {
            return "the function \"setDroppingThrough\"";
        }
        if (table->isDroppingThrough == nullptr) {
            return "the function \"isDroppingThrough\"";
        }
        if (table->setBodyShape == nullptr) {
            return "the function \"setBodyShape\"";
        }
        if (table->addChild == nullptr) {
            return "the function \"addChild\"";
        }
        if (table->removeChild == nullptr) {
            return "the function \"removeChild\"";
        }
        if (table->collectOverlaps == nullptr) {
            return "the function \"collectOverlaps\"";
        }
        if (table->getBodyBounds == nullptr) {
            return "the function \"getBodyBounds\"";
        }
        if (table->readBodyContacts == nullptr) {
            return "the function \"readBodyContacts\"";
        }
        if (table->isTouching == nullptr) {
            return "the function \"isTouching\"";
        }
        if (table->readBodyOutlines == nullptr) {
            return "the function \"readBodyOutlines\"";
        }
        if (table->readParts == nullptr) {
            return "the function \"readParts\"";
        }
        if (table->overlapParts == nullptr) {
            return "the function \"overlapParts\"";
        }
        if (table->applyWind == nullptr) {
            return "the function \"applyWind\"";
        }
        if (table->getClosestPoint == nullptr) {
            return "the function \"getClosestPoint\"";
        }
        if (table->isSolidPolygon == nullptr) {
            return "the function \"isSolidPolygon\"";
        }
        if (table->toWorldPoint == nullptr) {
            return "the function \"toWorldPoint\"";
        }
        if (table->toLocalPoint == nullptr) {
            return "the function \"toLocalPoint\"";
        }
        if (table->toWorldVector == nullptr) {
            return "the function \"toWorldVector\"";
        }
        if (table->addJoint == nullptr) {
            return "the function \"addJoint\"";
        }
        if (table->destroyJoint == nullptr) {
            return "the function \"destroyJoint\"";
        }
        if (table->isJointValid == nullptr) {
            return "the function \"isJointValid\"";
        }
        if (table->getJointType == nullptr) {
            return "the function \"getJointType\"";
        }
        if (table->getJointBodies == nullptr) {
            return "the function \"getJointBodies\"";
        }
        if (table->collectBodyJoints == nullptr) {
            return "the function \"collectBodyJoints\"";
        }
        if (table->getJointValue == nullptr) {
            return "the function \"getJointValue\"";
        }
        if (table->setJointValue == nullptr) {
            return "the function \"setJointValue\"";
        }
        if (table->getJointVector == nullptr) {
            return "the function \"getJointVector\"";
        }
        if (table->setJointVector == nullptr) {
            return "the function \"setJointVector\"";
        }
        if (table->getJointLoad == nullptr) {
            return "the function \"getJointLoad\"";
        }
        if (table->getConstraintSpring == nullptr) {
            return "the function \"getConstraintSpring\"";
        }
        if (table->setConstraintSpring == nullptr) {
            return "the function \"setConstraintSpring\"";
        }
        if (table->getJointSpring == nullptr) {
            return "the function \"getJointSpring\"";
        }
        if (table->setJointSpring == nullptr) {
            return "the function \"setJointSpring\"";
        }
        if (table->getJointMotor == nullptr) {
            return "the function \"getJointMotor\"";
        }
        if (table->setJointMotor == nullptr) {
            return "the function \"setJointMotor\"";
        }
        if (table->setJointLimits == nullptr) {
            return "the function \"setJointLimits\"";
        }
        if (table->createCharacter == nullptr) {
            return "the function \"createCharacter\"";
        }
        if (table->castRay == nullptr) {
            return "the function \"castRay\"";
        }
        if (table->castRayAll == nullptr) {
            return "the function \"castRayAll\"";
        }
        if (table->castShape == nullptr) {
            return "the function \"castShape\"";
        }
        if (table->castShapeAll == nullptr) {
            return "the function \"castShapeAll\"";
        }
        if (table->overlapShape == nullptr) {
            return "the function \"overlapShape\"";
        }
        if (table->queryPoint == nullptr) {
            return "the function \"queryPoint\"";
        }
        if (table->queryCircle == nullptr) {
            return "the function \"queryCircle\"";
        }
        if (table->queryRect == nullptr) {
            return "the function \"queryRect\"";
        }
        if (table->pick == nullptr) {
            return "the function \"pick\"";
        }
        if (table->findBodies == nullptr) {
            return "the function \"findBodies\"";
        }
        if (table->castLine == nullptr) {
            return "the function \"castLine\"";
        }
        if (table->getBodyCategory == nullptr) {
            return "the function \"getBodyCategory\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void step(float deltaSeconds) const noexcept {
        table->step(self, deltaSeconds);
    }

    void readEvents(Simulation2DClient::Event kind, HaylenSink contacts) const noexcept {
        table->readEvents(self, static_cast<std::uint32_t>(kind), contacts);
    }

    void readJointBreaks(HaylenSink breaks) const noexcept {
        table->readJointBreaks(self, breaks);
    }

    void readMoves(HaylenSink moves) const noexcept {
        table->readMoves(self, moves);
    }

    void setContactFilter(ContactFilter2DClient filter) const noexcept {
        table->setContactFilter(self, filter.getObject());
    }

    void configure(const Simulation2DClient::Settings& options) const {
        const HaylenPhysics2DSimulation2DSettings optionsValue = Simulation2DClient::Settings::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    [[nodiscard]] Simulation2DClient::Settings getSettings() const noexcept {
        HaylenPhysics2DSimulation2DSettings result{};
        table->getSettings(self, &result);
        return Simulation2DClient::Settings::fromC(result);
    }

    void wakeAll() const noexcept {
        table->wakeAll(self);
    }

    [[nodiscard]] Simulation2DClient::Stats getStats() const noexcept {
        HaylenPhysics2DSimulation2DStats result{};
        table->getStats(self, &result);
        return Simulation2DClient::Stats::fromC(result);
    }

    [[nodiscard]] std::uint64_t getActiveBodyCount() const noexcept {
        return table->getActiveBodyCount(self);
    }

    void drawDebug(haylen::debug::DebugDrawClient target) const noexcept {
        table->drawDebug(self, target.getObject());
    }

    [[nodiscard]] std::uint64_t computeStateHash() const noexcept {
        return table->computeStateHash(self);
    }

    void saveState(HaylenSink bytes) const noexcept {
        table->saveState(self, bytes);
    }

    [[nodiscard]] bool restoreState(std::span<const std::byte> state) const noexcept {
        return table->restoreState(self, haylen::core::ContractValues::toC(state));
    }

    [[nodiscard]] std::uint64_t computeLayoutHash() const noexcept {
        return table->computeLayoutHash(self);
    }

    [[nodiscard]] HaylenHandle addBody(const Simulation2DClient::BodyOptions& options) const {
        const HaylenPhysics2DSimulation2DBodyOptions optionsValue = Simulation2DClient::BodyOptions::toC(options);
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

    [[nodiscard]] std::uint64_t getBodySlot(HaylenHandle body) const noexcept {
        return table->getBodySlot(self, body);
    }

    [[nodiscard]] Simulation2DClient::BodyType getBodyType(HaylenHandle body) const noexcept {
        return static_cast<Simulation2DClient::BodyType>(table->getBodyType(self, body));
    }

    void setBodyType(HaylenHandle body, Simulation2DClient::BodyType value) const noexcept {
        table->setBodyType(self, body, static_cast<std::uint32_t>(value));
    }

    [[nodiscard]] Simulation2DClient::BodyTransform getBodyTransform(HaylenHandle body) const noexcept {
        HaylenPhysics2DSimulation2DBodyTransform result{};
        table->getBodyTransform(self, body, &result);
        return Simulation2DClient::BodyTransform::fromC(result);
    }

    void setBodyTransform(HaylenHandle body, const Simulation2DClient::BodyTransform& value) const {
        const HaylenPhysics2DSimulation2DBodyTransform valueValue = Simulation2DClient::BodyTransform::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBodyTransform(self, body, &valueValue, failure.getError());
        failure.check(code, kName, "setBodyTransform");
    }

    void moveBody(HaylenHandle body, const Simulation2DClient::BodyTransform& target, float seconds) const {
        const HaylenPhysics2DSimulation2DBodyTransform targetValue = Simulation2DClient::BodyTransform::toC(target);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->moveBody(self, body, &targetValue, seconds, failure.getError());
        failure.check(code, kName, "moveBody");
    }

    [[nodiscard]] haylen::math::Vec2 getBodyVector(HaylenHandle body, Simulation2DClient::BodyVector which) const noexcept {
        return haylen::core::ContractValues::fromC(table->getBodyVector(self, body, static_cast<std::uint32_t>(which)));
    }

    void setBodyLinearVelocity(HaylenHandle body, haylen::math::Vec2 value) const noexcept {
        table->setBodyLinearVelocity(self, body, haylen::core::ContractValues::toC(value));
    }

    [[nodiscard]] float getBodyValue(HaylenHandle body, Simulation2DClient::BodyValue which) const noexcept {
        return table->getBodyValue(self, body, static_cast<std::uint32_t>(which));
    }

    void setBodyValue(HaylenHandle body, Simulation2DClient::BodyValue which, float value) const noexcept {
        table->setBodyValue(self, body, static_cast<std::uint32_t>(which), value);
    }

    [[nodiscard]] bool hasBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) const noexcept {
        return table->hasBodyFlag(self, body, static_cast<std::uint32_t>(which));
    }

    void enableBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) const noexcept {
        table->enableBodyFlag(self, body, static_cast<std::uint32_t>(which));
    }

    void disableBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) const noexcept {
        table->disableBodyFlag(self, body, static_cast<std::uint32_t>(which));
    }

    [[nodiscard]] bool hasFastRotation(HaylenHandle body) const noexcept {
        return table->hasFastRotation(self, body);
    }

    [[nodiscard]] Simulation2DClient::MotionLocks getMotionLocks(HaylenHandle body) const noexcept {
        HaylenPhysics2DSimulation2DMotionLocks result{};
        table->getMotionLocks(self, body, &result);
        return Simulation2DClient::MotionLocks::fromC(result);
    }

    void setMotionLocks(HaylenHandle body, const Simulation2DClient::MotionLocks& value) const {
        const HaylenPhysics2DSimulation2DMotionLocks valueValue = Simulation2DClient::MotionLocks::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMotionLocks(self, body, &valueValue, failure.getError());
        failure.check(code, kName, "setMotionLocks");
    }

    [[nodiscard]] Simulation2DClient::MassData getMassData(HaylenHandle body) const noexcept {
        HaylenPhysics2DSimulation2DMassData result{};
        table->getMassData(self, body, &result);
        return Simulation2DClient::MassData::fromC(result);
    }

    void setMassData(HaylenHandle body, const Simulation2DClient::MassData& value) const {
        const HaylenPhysics2DSimulation2DMassData valueValue = Simulation2DClient::MassData::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMassData(self, body, &valueValue, failure.getError());
        failure.check(code, kName, "setMassData");
    }

    void resetMass(HaylenHandle body) const noexcept {
        table->resetMass(self, body);
    }

    [[nodiscard]] haylen::math::Vec2 getVelocityAt(HaylenHandle body, haylen::math::Vec2 point) const noexcept {
        return haylen::core::ContractValues::fromC(table->getVelocityAt(self, body, haylen::core::ContractValues::toC(point)));
    }

    void pushBody(HaylenHandle body, const Simulation2DClient::Push& push) const {
        const HaylenPhysics2DSimulation2DPush pushValue = Simulation2DClient::Push::toC(push);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pushBody(self, body, &pushValue, failure.getError());
        failure.check(code, kName, "pushBody");
    }

    void turnBody(HaylenHandle body, const Simulation2DClient::Turn& turn) const {
        const HaylenPhysics2DSimulation2DTurn turnValue = Simulation2DClient::Turn::toC(turn);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->turnBody(self, body, &turnValue, failure.getError());
        failure.check(code, kName, "turnBody");
    }

    void setDroppingThrough(HaylenHandle body, float seconds) const noexcept {
        table->setDroppingThrough(self, body, seconds);
    }

    [[nodiscard]] bool isDroppingThrough(HaylenHandle body) const noexcept {
        return table->isDroppingThrough(self, body);
    }

    void setBodyShape(HaylenHandle body, const Simulation2DClient::BodyShape& shape) const {
        const HaylenPhysics2DSimulation2DBodyShape shapeValue = Simulation2DClient::BodyShape::toC(shape);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBodyShape(self, body, &shapeValue, failure.getError());
        failure.check(code, kName, "setBodyShape");
    }

    void addChild(HaylenHandle body, HaylenHandle compound) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addChild(self, body, compound, failure.getError());
        failure.check(code, kName, "addChild");
    }

    void removeChild(HaylenHandle body, HaylenHandle compound, std::uint32_t index) const noexcept {
        table->removeChild(self, body, compound, index);
    }

    void collectOverlaps(HaylenHandle body, HaylenSink bodies) const noexcept {
        table->collectOverlaps(self, body, bodies);
    }

    [[nodiscard]] haylen::math::Rect2D getBodyBounds(HaylenHandle body) const noexcept {
        return haylen::core::ContractValues::fromC(table->getBodyBounds(self, body));
    }

    void readBodyContacts(HaylenHandle body, HaylenSink contacts) const noexcept {
        table->readBodyContacts(self, body, contacts);
    }

    [[nodiscard]] bool isTouching(HaylenHandle body) const noexcept {
        return table->isTouching(self, body);
    }

    void readBodyOutlines(HaylenHandle body, HaylenSink outlines) const noexcept {
        table->readBodyOutlines(self, body, outlines);
    }

    void readParts(HaylenHandle body, Simulation2DClient::Space space, HaylenSink parts) const noexcept {
        table->readParts(self, body, static_cast<std::uint32_t>(space), parts);
    }

    void overlapParts(haylen::math::Rect2D area, Simulation2DClient::Space space, HaylenSink parts) const noexcept {
        table->overlapParts(self, haylen::core::ContractValues::toC(area), static_cast<std::uint32_t>(space), parts);
    }

    void applyWind(HaylenHandle part, const Simulation2DClient::Wind& wind) const {
        const HaylenPhysics2DSimulation2DWind windValue = Simulation2DClient::Wind::toC(wind);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyWind(self, part, &windValue, failure.getError());
        failure.check(code, kName, "applyWind");
    }

    [[nodiscard]] Simulation2DClient::ClosestPoint getClosestPoint(HaylenHandle body, haylen::math::Vec2 point) const noexcept {
        HaylenPhysics2DSimulation2DClosestPoint result{};
        table->getClosestPoint(self, body, haylen::core::ContractValues::toC(point), &result);
        return Simulation2DClient::ClosestPoint::fromC(result);
    }

    [[nodiscard]] bool isSolidPolygon(std::span<const HaylenVec2> points) const noexcept {
        return table->isSolidPolygon(self, points.data(), points.size());
    }

    [[nodiscard]] haylen::math::Vec2 toWorldPoint(HaylenHandle body, haylen::math::Vec2 local) const noexcept {
        return haylen::core::ContractValues::fromC(table->toWorldPoint(self, body, haylen::core::ContractValues::toC(local)));
    }

    [[nodiscard]] haylen::math::Vec2 toLocalPoint(HaylenHandle body, haylen::math::Vec2 point) const noexcept {
        return haylen::core::ContractValues::fromC(table->toLocalPoint(self, body, haylen::core::ContractValues::toC(point)));
    }

    [[nodiscard]] haylen::math::Vec2 toWorldVector(HaylenHandle body, haylen::math::Vec2 local) const noexcept {
        return haylen::core::ContractValues::fromC(table->toWorldVector(self, body, haylen::core::ContractValues::toC(local)));
    }

    [[nodiscard]] HaylenHandle addJoint(const Simulation2DClient::JointOptions& options) const {
        const HaylenPhysics2DSimulation2DJointOptions optionsValue = Simulation2DClient::JointOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addJoint(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "addJoint");
        return result;
    }

    void destroyJoint(HaylenHandle joint) const noexcept {
        table->destroyJoint(self, joint);
    }

    [[nodiscard]] bool isJointValid(HaylenHandle joint) const noexcept {
        return table->isJointValid(self, joint);
    }

    [[nodiscard]] Simulation2DClient::JointType getJointType(HaylenHandle joint) const noexcept {
        return static_cast<Simulation2DClient::JointType>(table->getJointType(self, joint));
    }

    [[nodiscard]] Simulation2DClient::JointBodies getJointBodies(HaylenHandle joint) const noexcept {
        HaylenPhysics2DSimulation2DJointBodies result{};
        table->getJointBodies(self, joint, &result);
        return Simulation2DClient::JointBodies::fromC(result);
    }

    void collectBodyJoints(HaylenHandle body, HaylenSink joints) const noexcept {
        table->collectBodyJoints(self, body, joints);
    }

    [[nodiscard]] float getJointValue(HaylenHandle joint, Simulation2DClient::JointValue which) const noexcept {
        return table->getJointValue(self, joint, static_cast<std::uint32_t>(which));
    }

    void setJointValue(HaylenHandle joint, Simulation2DClient::JointValue which, float value) const noexcept {
        table->setJointValue(self, joint, static_cast<std::uint32_t>(which), value);
    }

    [[nodiscard]] haylen::math::Vec2 getJointVector(HaylenHandle joint, Simulation2DClient::JointVector which) const noexcept {
        return haylen::core::ContractValues::fromC(table->getJointVector(self, joint, static_cast<std::uint32_t>(which)));
    }

    void setJointVector(HaylenHandle joint, Simulation2DClient::JointVector which, haylen::math::Vec2 value) const noexcept {
        table->setJointVector(self, joint, static_cast<std::uint32_t>(which), haylen::core::ContractValues::toC(value));
    }

    [[nodiscard]] Simulation2DClient::Load getJointLoad(HaylenHandle joint) const noexcept {
        HaylenPhysics2DSimulation2DLoad result{};
        table->getJointLoad(self, joint, &result);
        return Simulation2DClient::Load::fromC(result);
    }

    [[nodiscard]] Simulation2DClient::Spring getConstraintSpring(HaylenHandle joint) const noexcept {
        HaylenPhysics2DSimulation2DSpring result{};
        table->getConstraintSpring(self, joint, &result);
        return Simulation2DClient::Spring::fromC(result);
    }

    void setConstraintSpring(HaylenHandle joint, const Simulation2DClient::Spring& value) const {
        const HaylenPhysics2DSimulation2DSpring valueValue = Simulation2DClient::Spring::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setConstraintSpring(self, joint, &valueValue, failure.getError());
        failure.check(code, kName, "setConstraintSpring");
    }

    [[nodiscard]] Simulation2DClient::Spring getJointSpring(HaylenHandle joint) const noexcept {
        HaylenPhysics2DSimulation2DSpring result{};
        table->getJointSpring(self, joint, &result);
        return Simulation2DClient::Spring::fromC(result);
    }

    void setJointSpring(HaylenHandle joint, const Simulation2DClient::Spring& value) const {
        const HaylenPhysics2DSimulation2DSpring valueValue = Simulation2DClient::Spring::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setJointSpring(self, joint, &valueValue, failure.getError());
        failure.check(code, kName, "setJointSpring");
    }

    [[nodiscard]] Simulation2DClient::Motor getJointMotor(HaylenHandle joint) const noexcept {
        HaylenPhysics2DSimulation2DMotor result{};
        table->getJointMotor(self, joint, &result);
        return Simulation2DClient::Motor::fromC(result);
    }

    void setJointMotor(HaylenHandle joint, const Simulation2DClient::Motor& value) const {
        const HaylenPhysics2DSimulation2DMotor valueValue = Simulation2DClient::Motor::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setJointMotor(self, joint, &valueValue, failure.getError());
        failure.check(code, kName, "setJointMotor");
    }

    void setJointLimits(HaylenHandle joint, float lower, float upper) const noexcept {
        table->setJointLimits(self, joint, lower, upper);
    }

    [[nodiscard]] CharacterMotion2DClient createCharacter(HaylenHandle body, const Simulation2DClient::CharacterOptions& options) const {
        const HaylenPhysics2DSimulation2DCharacterOptions optionsValue = Simulation2DClient::CharacterOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createCharacter(self, body, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createCharacter");
        failure.requireWhole<CharacterMotion2DClient>(result, kName, "createCharacter");
        return CharacterMotion2DClient(result);
    }

    [[nodiscard]] Simulation2DClient::Hit castRay(const Simulation2DClient::Ray& ray, Simulation2DClient::Collect collect, const Simulation2DClient::QueryFilter& filter) const {
        const HaylenPhysics2DSimulation2DRay rayValue = Simulation2DClient::Ray::toC(ray);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        HaylenPhysics2DSimulation2DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castRay(self, &rayValue, static_cast<std::uint32_t>(collect), &filterValue, &result, failure.getError());
        failure.check(code, kName, "castRay");
        return Simulation2DClient::Hit::fromC(result);
    }

    void castRayAll(const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter, HaylenSink hits) const {
        const HaylenPhysics2DSimulation2DRay rayValue = Simulation2DClient::Ray::toC(ray);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castRayAll(self, &rayValue, &filterValue, hits, failure.getError());
        failure.check(code, kName, "castRayAll");
    }

    [[nodiscard]] Simulation2DClient::Hit castShape(const Simulation2DClient::ShapeCast& cast, Simulation2DClient::Collect collect, const Simulation2DClient::QueryFilter& filter) const {
        const HaylenPhysics2DSimulation2DShapeCast castValue = Simulation2DClient::ShapeCast::toC(cast);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        HaylenPhysics2DSimulation2DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShape(self, &castValue, static_cast<std::uint32_t>(collect), &filterValue, &result, failure.getError());
        failure.check(code, kName, "castShape");
        return Simulation2DClient::Hit::fromC(result);
    }

    void castShapeAll(const Simulation2DClient::ShapeCast& cast, const Simulation2DClient::QueryFilter& filter, HaylenSink hits) const {
        const HaylenPhysics2DSimulation2DShapeCast castValue = Simulation2DClient::ShapeCast::toC(cast);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShapeAll(self, &castValue, &filterValue, hits, failure.getError());
        failure.check(code, kName, "castShapeAll");
    }

    void overlapShape(HaylenHandle shape, const Simulation2DClient::BodyTransform& transform, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DBodyTransform transformValue = Simulation2DClient::BodyTransform::toC(transform);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->overlapShape(self, shape, &transformValue, &filterValue, bodies, failure.getError());
        failure.check(code, kName, "overlapShape");
    }

    void queryPoint(haylen::math::Vec2 point, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryPoint(self, haylen::core::ContractValues::toC(point), &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryPoint");
    }

    void queryCircle(const Simulation2DClient::Circle& circle, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DCircle circleValue = Simulation2DClient::Circle::toC(circle);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryCircle(self, &circleValue, &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryCircle");
    }

    void queryRect(haylen::math::Rect2D area, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryRect(self, haylen::core::ContractValues::toC(area), &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryRect");
    }

    void pick(haylen::math::Vec2 point, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pick(self, haylen::core::ContractValues::toC(point), radius, &filterValue, bodies, failure.getError());
        failure.check(code, kName, "pick");
    }

    void findBodies(const Simulation2DClient::Search& search, HaylenSink found) const {
        const HaylenPhysics2DSimulation2DSearch searchValue = Simulation2DClient::Search::toC(search);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findBodies(self, &searchValue, found, failure.getError());
        failure.check(code, kName, "findBodies");
    }

    [[nodiscard]] HaylenHandle castLine(const Simulation2DClient::Line& line) const {
        const HaylenPhysics2DSimulation2DLine lineValue = Simulation2DClient::Line::toC(line);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castLine(self, &lineValue, &result, failure.getError());
        failure.check(code, kName, "castLine");
        return result;
    }

    [[nodiscard]] std::uint32_t getBodyCategory(HaylenHandle body) const noexcept {
        return table->getBodyCategory(self, body);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPhysics2DSimulation2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::BodyType> : EnumTable<haylen::physics2d::Simulation2DClient::BodyType> {
    static constexpr std::array<Entry, 3> kNames{{{"static", Value::Static}, {"kinematic", Value::Kinematic}, {"dynamic", Value::Dynamic}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::BodyValue> : EnumTable<haylen::physics2d::Simulation2DClient::BodyValue> {
    static constexpr std::array<Entry, 6> kNames{{{"angularVelocity", Value::AngularVelocity}, {"linearDamping", Value::LinearDamping}, {"angularDamping", Value::AngularDamping}, {"gravityScale", Value::GravityScale}, {"continuousThreshold", Value::ContinuousThreshold}, {"sleepVelocity", Value::SleepVelocity}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::BodyVector> : EnumTable<haylen::physics2d::Simulation2DClient::BodyVector> {
    static constexpr std::array<Entry, 2> kNames{{{"linearVelocity", Value::LinearVelocity}, {"worldCenter", Value::WorldCenter}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::BodyFlag> : EnumTable<haylen::physics2d::Simulation2DClient::BodyFlag> {
    static constexpr std::array<Entry, 4> kNames{{{"bullet", Value::Bullet}, {"awake", Value::Awake}, {"sleepEnabled", Value::SleepEnabled}, {"enabled", Value::Enabled}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::PushKind> : EnumTable<haylen::physics2d::Simulation2DClient::PushKind> {
    static constexpr std::array<Entry, 2> kNames{{{"force", Value::Force}, {"impulse", Value::Impulse}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::JointType> : EnumTable<haylen::physics2d::Simulation2DClient::JointType> {
    static constexpr std::array<Entry, 8> kNames{{{"fixed", Value::Fixed}, {"distance", Value::Distance}, {"hinge", Value::Hinge}, {"slider", Value::Slider}, {"wheel", Value::Wheel}, {"target", Value::Target}, {"motor", Value::Motor}, {"filter", Value::Filter}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::MotorState> : EnumTable<haylen::physics2d::Simulation2DClient::MotorState> {
    static constexpr std::array<Entry, 3> kNames{{{"off", Value::Off}, {"velocity", Value::Velocity}, {"position", Value::Position}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::JointValue> : EnumTable<haylen::physics2d::Simulation2DClient::JointValue> {
    static constexpr std::array<Entry, 13> kNames{{{"linearSeparation", Value::LinearSeparation}, {"angularSeparation", Value::AngularSeparation}, {"breakForce", Value::BreakForce}, {"breakTorque", Value::BreakTorque}, {"angle", Value::Angle}, {"position", Value::Position}, {"length", Value::Length}, {"lower", Value::Lower}, {"upper", Value::Upper}, {"restLength", Value::RestLength}, {"motorForce", Value::MotorForce}, {"motorTorque", Value::MotorTorque}, {"angularOffset", Value::AngularOffset}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::JointVector> : EnumTable<haylen::physics2d::Simulation2DClient::JointVector> {
    static constexpr std::array<Entry, 4> kNames{{{"point", Value::Point}, {"secondPoint", Value::SecondPoint}, {"target", Value::Target}, {"linearOffset", Value::LinearOffset}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::Event> : EnumTable<haylen::physics2d::Simulation2DClient::Event> {
    static constexpr std::array<Entry, 5> kNames{{{"contactBegin", Value::ContactBegin}, {"contactEnd", Value::ContactEnd}, {"contactHit", Value::ContactHit}, {"sensorBegin", Value::SensorBegin}, {"sensorEnd", Value::SensorEnd}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::Collect> : EnumTable<haylen::physics2d::Simulation2DClient::Collect> {
    static constexpr std::array<Entry, 2> kNames{{{"closest", Value::Closest}, {"any", Value::Any}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::Space> : EnumTable<haylen::physics2d::Simulation2DClient::Space> {
    static constexpr std::array<Entry, 2> kNames{{{"body", Value::Body}, {"world", Value::World}}};
};

template <> struct EnumNames<haylen::physics2d::Simulation2DClient::PartKind> : EnumTable<haylen::physics2d::Simulation2DClient::PartKind> {
    static constexpr std::array<Entry, 5> kNames{{{"circle", Value::Circle}, {"capsule", Value::Capsule}, {"segment", Value::Segment}, {"polygon", Value::Polygon}, {"chainSegment", Value::ChainSegment}}};
};

} // namespace haylen::core
