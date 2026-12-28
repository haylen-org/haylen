#include "3d/physics/ContractTypes3D.hpp"

#include <algorithm>
#include <format>
#include <variant>

#include "3d/physics/ContractShape3D.hpp"
#include "3d/physics/ContractSoftBodyShape3D.hpp"
#include "3d/physics/LentShape3D.hpp"
#include "3d/physics/LentSoftBodyShape3D.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Spline3D.hpp"

namespace haylen::physics3d {

HaylenSink ContractTypes3D::appendBytesTo(std::vector<std::byte>& bytes) noexcept {
    return {.write = &ContractTypes3D::appendBytes, .user = &bytes};
}

void ContractTypes3D::writeBytes(HaylenSink sink, std::span<const std::byte> bytes) {
    write(sink, StatePiece3D{.data = bytes});
}

void ContractTypes3D::appendBytes(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const std::span<const std::byte> piece = core::ContractStruct::read<StatePiece3D>(item).data;
        auto& bytes = *static_cast<std::vector<std::byte>*>(user);
        bytes.insert(bytes.end(), piece.begin(), piece.end());
    });
    // clang-format on
}

Simulation3DClient::Settings ContractTypes3D::toContract(const WorldSettings3D& value) noexcept {
    return {
        .gravity = value.gravity,
        .collisionSteps = value.collisionSteps,
        .velocitySteps = value.velocitySteps,
        .positionSteps = value.positionSteps,
        .sleepEnabled = value.sleepEnabled,
        .timeBeforeSleep = value.timeBeforeSleep,
        .sleepVelocity = value.sleepVelocity,
        .speculativeContactDistance = value.speculativeContactDistance,
        .penetrationSlop = value.penetrationSlop,
        .restitutionThreshold = value.restitutionThreshold,
        .hitThreshold = value.hitThreshold,
        .maxBodies = value.maxBodies,
        .maxBodyPairs = value.maxBodyPairs,
        .maxContactConstraints = value.maxContactConstraints,
        .threads = value.threads,
        .interpolate = value.interpolate,
        .enhancedInternalEdgeRemoval = value.enhancedInternalEdgeRemoval,
    };
}

WorldSettings3D ContractTypes3D::fromContract(const Simulation3DClient::Settings& value) noexcept {
    WorldSettings3D settings;
    settings.gravity = value.gravity;
    settings.collisionSteps = value.collisionSteps;
    settings.velocitySteps = value.velocitySteps;
    settings.positionSteps = value.positionSteps;
    settings.sleepEnabled = value.sleepEnabled;
    settings.timeBeforeSleep = value.timeBeforeSleep;
    settings.sleepVelocity = value.sleepVelocity;
    settings.speculativeContactDistance = value.speculativeContactDistance;
    settings.penetrationSlop = value.penetrationSlop;
    settings.restitutionThreshold = value.restitutionThreshold;
    settings.hitThreshold = value.hitThreshold;
    settings.maxBodies = value.maxBodies;
    settings.maxBodyPairs = value.maxBodyPairs;
    settings.maxContactConstraints = value.maxContactConstraints;
    settings.threads = value.threads;
    settings.interpolate = value.interpolate;
    settings.enhancedInternalEdgeRemoval = value.enhancedInternalEdgeRemoval;
    return settings;
}

Simulation3DClient::Stats ContractTypes3D::toContract(const WorldStats3D& value) noexcept {
    return {
        .bodies = value.bodies,
        .softBodies = value.softBodies,
        .activeBodies = value.activeBodies,
        .stepThreads = value.stepThreads,
        .stepMilliseconds = value.stepMilliseconds,
        .temporaryMemory = value.temporaryMemory,
        .temporaryMemoryPeak = value.temporaryMemoryPeak,
    };
}

WorldStats3D ContractTypes3D::fromContract(const Simulation3DClient::Stats& value) noexcept {
    return {
        .bodies = value.bodies,
        .softBodies = value.softBodies,
        .activeBodies = value.activeBodies,
        .stepThreads = value.stepThreads,
        .stepMilliseconds = value.stepMilliseconds,
        .temporaryMemory = static_cast<std::size_t>(value.temporaryMemory),
        .temporaryMemoryPeak = static_cast<std::size_t>(value.temporaryMemoryPeak),
    };
}

Simulation3DClient::StepReport ContractTypes3D::toContract(const Simulation3D::StepReport& value) noexcept {
    return {.bodyPairsFull = value.bodyPairsFull, .contactConstraintsFull = value.contactConstraintsFull};
}

Simulation3D::StepReport ContractTypes3D::fromContract(const Simulation3DClient::StepReport& value) noexcept {
    return {.bodyPairsFull = value.bodyPairsFull, .contactConstraintsFull = value.contactConstraintsFull};
}

BodyTransform3D ContractTypes3D::toContract(const Body3D::Transform& value) noexcept {
    return {.position = value.position, .rotation = value.rotation};
}

Body3D::Transform ContractTypes3D::fromContract(const BodyTransform3D& value) noexcept {
    return {.position = value.position, .rotation = value.rotation};
}

Simulation3DClient::MotionLocks ContractTypes3D::toContract(const Body3D::MotionLocks& value) noexcept {
    return {.x = value.x, .y = value.y, .z = value.z, .rotationX = value.rotationX, .rotationY = value.rotationY, .rotationZ = value.rotationZ};
}

Body3D::MotionLocks ContractTypes3D::fromContract(const Simulation3DClient::MotionLocks& value) noexcept {
    return {.x = value.x, .y = value.y, .z = value.z, .rotationX = value.rotationX, .rotationY = value.rotationY, .rotationZ = value.rotationZ};
}

Simulation3DClient::Events ContractTypes3D::toContract(const Body3D::Events& value) noexcept {
    return {.contact = value.contact, .persist = value.persist, .hit = value.hit, .sensor = value.sensor, .sleep = value.sleep};
}

Body3D::Events ContractTypes3D::fromContract(const Simulation3DClient::Events& value) noexcept {
    return {.contact = value.contact, .persist = value.persist, .hit = value.hit, .sensor = value.sensor, .sleep = value.sleep};
}

Simulation3DClient::Filter ContractTypes3D::toContract(const CollisionFilter3D& value) noexcept {
    return {.category = value.category, .mask = value.mask, .group = value.group};
}

CollisionFilter3D ContractTypes3D::fromContract(const Simulation3DClient::Filter& value) noexcept {
    return {.category = value.category, .mask = value.mask, .group = value.group};
}

Simulation3DClient::Spring ContractTypes3D::toContract(const Joint3D::Spring& value) noexcept {
    return {.mode = toEnum<Simulation3DClient::SpringMode>(value.mode), .frequency = value.frequency, .stiffness = value.stiffness, .damping = value.damping};
}

Joint3D::Spring ContractTypes3D::fromContract(const Simulation3DClient::Spring& value) noexcept {
    return {.mode = toEnum<Joint3D::SpringMode>(value.mode), .frequency = value.frequency, .stiffness = value.stiffness, .damping = value.damping};
}

Simulation3DClient::Motor ContractTypes3D::toContract(const Joint3D::Motor& value) noexcept {
    return {
        .state = toEnum<Simulation3DClient::MotorState>(value.state),
        .targetVelocity = value.targetVelocity,
        .targetPosition = value.targetPosition,
        .maxForce = value.maxForce,
        .maxTorque = value.maxTorque,
        .spring = toContract(value.spring),
    };
}

Joint3D::Motor ContractTypes3D::fromContract(const Simulation3DClient::Motor& value) noexcept {
    return {
        .state = toEnum<Joint3D::MotorState>(value.state),
        .targetVelocity = value.targetVelocity,
        .targetPosition = value.targetPosition,
        .maxForce = value.maxForce,
        .maxTorque = value.maxTorque,
        .spring = fromContract(value.spring),
    };
}

Simulation3DClient::AxisSettings ContractTypes3D::toContract(const Joint3D::AxisSettings& value) noexcept {
    return {
        .mode = toEnum<Simulation3DClient::AxisMode>(value.mode),
        .lower = value.lower,
        .upper = value.upper,
        .limitSpring = toContract(value.limitSpring),
        .friction = value.friction,
        .motor = toContract(value.motor),
    };
}

Joint3D::AxisSettings ContractTypes3D::fromContract(const Simulation3DClient::AxisSettings& value) noexcept {
    return {
        .mode = toEnum<Joint3D::AxisMode>(value.mode),
        .lower = value.lower,
        .upper = value.upper,
        .limitSpring = fromContract(value.limitSpring),
        .friction = value.friction,
        .motor = fromContract(value.motor),
    };
}

Simulation3DClient::Load ContractTypes3D::toContract(const Joint3D::Load& value) noexcept {
    return {.force = value.force, .torque = value.torque};
}

Joint3D::Load ContractTypes3D::fromContract(const Simulation3DClient::Load& value) noexcept {
    return {.force = value.force, .torque = value.torque};
}

Simulation3DClient::Forces ContractTypes3D::toContract(const Simulation3D::Forces& value) noexcept {
    return {.force = value.force, .torque = value.torque};
}

Simulation3D::Forces ContractTypes3D::fromContract(const Simulation3DClient::Forces& value) noexcept {
    return {.force = value.force, .torque = value.torque};
}

// A hit without a child of a compound crosses its child as -1.
Simulation3DClient::Hit ContractTypes3D::toContract(const Simulation3D::Hit& value) noexcept {
    return {
        .found = true,
        .body = value.body,
        .point = value.point,
        .normal = value.normal,
        .fraction = value.fraction,
        .depth = value.depth,
        .child = value.child ? static_cast<std::int32_t>(*value.child) : -1,
    };
}

Simulation3D::Hit ContractTypes3D::fromContract(const Simulation3DClient::Hit& value) noexcept {
    return {
        .body = value.body,
        .point = value.point,
        .normal = value.normal,
        .fraction = value.fraction,
        .depth = value.depth,
        .child = value.child < 0 ? std::nullopt : std::optional<std::uint32_t>(static_cast<std::uint32_t>(value.child)),
    };
}

Simulation3D::BodyId ContractTypes3D::fromContract(const Simulation3DClient::BodyEntry& value) noexcept {
    return value.body;
}

Simulation3D::JointId ContractTypes3D::fromContract(const Simulation3DClient::JointEntry& value) noexcept {
    return value.joint;
}

Simulation3D::SoftBodyId ContractTypes3D::fromContract(const Simulation3DClient::SoftBodyEntry& value) noexcept {
    return value.softBody;
}

Simulation3DClient::Ray ContractTypes3D::toContract(const math::Ray3D& value) noexcept {
    return {.origin = value.origin, .direction = value.direction, .length = value.length};
}

math::Ray3D ContractTypes3D::fromContract(const Simulation3DClient::Ray& value) noexcept {
    return {.origin = value.origin, .direction = value.direction, .length = value.length};
}

Simulation3DClient::JointRow ContractTypes3D::toContract(const Simulation3D::JointRow& value) noexcept {
    return {
        .joint = value.joint,
        .other = value.other.value_or(0),
        .turn = value.turn,
        .otherTurn = value.otherTurn,
        .point = value.point,
        .otherPoint = value.otherPoint,
        .direction = value.direction,
        .otherDirection = value.otherDirection,
        .depth = value.depth,
        .velocity = value.velocity,
        .lower = value.lower,
        .upper = value.upper,
        .hasSpring = value.spring.has_value(),
        .spring = toContract(value.spring.value_or(Joint3D::Spring{})),
    };
}

Simulation3D::JointRow ContractTypes3D::fromContract(const Simulation3DClient::JointRow& value) noexcept {
    return {
        .joint = value.joint,
        .other = value.other == 0 ? std::nullopt : std::optional<Simulation3D::BodyId>(value.other),
        .turn = value.turn,
        .otherTurn = value.otherTurn,
        .point = value.point,
        .otherPoint = value.otherPoint,
        .direction = value.direction,
        .otherDirection = value.otherDirection,
        .depth = value.depth,
        .velocity = value.velocity,
        .lower = value.lower,
        .upper = value.upper,
        .spring = value.hasSpring ? std::optional<Joint3D::Spring>(fromContract(value.spring)) : std::nullopt,
    };
}

ContactFilter3DClient::ContactMaterial ContractTypes3D::toContract(const ContactListener3D::Settings& value) noexcept {
    return {.friction = value.friction, .restitution = value.restitution};
}

ContactListener3D::Settings ContractTypes3D::fromContract(const ContactFilter3DClient::ContactMaterial& value) noexcept {
    return {.friction = value.friction, .restitution = value.restitution};
}

CharacterMotion3DClient::Ground ContractTypes3D::toContract(const CharacterGround3D::Found& value) noexcept {
    return {.state = toEnum<CharacterMotion3DClient::GroundState>(value.state), .position = value.position, .normal = value.normal, .velocity = value.velocity, .body = value.body.value_or(0)};
}

CharacterGround3D::Found ContractTypes3D::fromContract(const CharacterMotion3DClient::Ground& value) noexcept {
    return {
        .state = toEnum<CharacterGround3D::State>(value.state),
        .position = value.position,
        .normal = value.normal,
        .velocity = value.velocity,
        .body = value.body == 0 ? std::nullopt : std::optional<std::uint64_t>(value.body),
    };
}

WheeledVehicleMotion3DClient::WheelState ContractTypes3D::toContract(const VehicleWheelState3D& value) noexcept {
    return {
        .transform = toContract(value.transform),
        .contact = value.contact,
        .ground = value.groundId.value_or(0),
        .contactPoint = value.contactPoint,
        .contactNormal = value.contactNormal,
        .suspensionLength = value.suspensionLength,
        .angularVelocity = value.angularVelocity,
        .steerAngle = value.steerAngle,
        .longitudinalSlip = value.longitudinalSlip,
        .lateralSlip = value.lateralSlip,
    };
}

// The vehicle turns the id of the ground into its body.
VehicleWheelState3D ContractTypes3D::fromContract(const WheeledVehicleMotion3DClient::WheelState& value) noexcept {
    VehicleWheelState3D state;
    state.transform = fromContract(value.transform);
    state.contact = value.contact;
    state.groundId = value.ground == 0 ? std::nullopt : std::optional<std::uint64_t>(value.ground);
    state.contactPoint = value.contactPoint;
    state.contactNormal = value.contactNormal;
    state.suspensionLength = value.suspensionLength;
    state.angularVelocity = value.angularVelocity;
    state.steerAngle = value.steerAngle;
    state.longitudinalSlip = value.longitudinalSlip;
    state.lateralSlip = value.lateralSlip;
    return state;
}

WheeledVehicleMotion3DClient::Input ContractTypes3D::toContract(const WheeledVehicle3D::Input& value) noexcept {
    return {.forward = value.forward, .right = value.right, .brake = value.brake, .handBrake = value.handBrake};
}

WheeledVehicle3D::Input ContractTypes3D::fromContract(const WheeledVehicleMotion3DClient::Input& value) noexcept {
    return {.forward = value.forward, .right = value.right, .brake = value.brake, .handBrake = value.handBrake};
}

TrackedVehicleMotion3DClient::Input ContractTypes3D::toContract(const TrackedVehicle3D::Input& value) noexcept {
    return {.forward = value.forward, .leftRatio = value.leftRatio, .rightRatio = value.rightRatio, .brake = value.brake};
}

TrackedVehicle3D::Input ContractTypes3D::fromContract(const TrackedVehicleMotion3DClient::Input& value) noexcept {
    return {.forward = value.forward, .leftRatio = value.leftRatio, .rightRatio = value.rightRatio, .brake = value.brake};
}

math::Vec3 ContractTypes3D::fromContract(const Shape3DClient::Corner& value) noexcept {
    return value.point;
}

Simulation3DClient::QueryFilter ContractTypes3D::toContract(const Simulation3D::QueryFilter& value) noexcept {
    return {.mask = value.mask, .sensors = value.sensors, .ignored = value.ignored};
}

Simulation3D::QueryFilter ContractTypes3D::fromContract(const Simulation3DClient::QueryFilter& value) noexcept {
    return {.mask = value.mask, .sensors = value.sensors, .ignored = value.ignored};
}

ContactFilter3DClient::Contact ContractTypes3D::toContract(const Simulation3D::Event& value, ContactPoints& points) noexcept {
    for (std::size_t index = 0; index < value.pointCount; ++index) {
        const ContactPoint3D& point = value.points[index];
        points[index] = ContactFilter3DClient::ContactPoint::toC({.point = point.point, .separation = point.separation, .normalImpulse = point.normalImpulse});
    }

    return {
        .kind = toEnum<ContactFilter3DClient::ContactKind>(value.kind),
        .first = value.first,
        .second = value.second,
        .normal = value.normal,
        .speed = value.speed,
        .tangentImpulse = value.tangentImpulse,
        .points = std::span(points.data(), value.pointCount),
    };
}

Simulation3D::Event ContractTypes3D::fromContract(const ContactFilter3DClient::Contact& value) {
    if (value.points.size() > ContactEvent3D::kMaxPoints) {
        throw std::invalid_argument(std::format("A contact holds at most {} points, and the contact of the plugin has {}.", ContactEvent3D::kMaxPoints, value.points.size()));
    }

    Simulation3D::Event event{.kind = toEnum<Simulation3D::Event::Kind>(value.kind), .first = value.first, .second = value.second, .normal = value.normal, .speed = value.speed, .tangentImpulse = value.tangentImpulse};
    for (std::size_t index = 0; index < value.points.size(); ++index) {
        const ContactFilter3DClient::ContactPoint point = ContactFilter3DClient::ContactPoint::fromC(value.points[index]);
        event.points[index] = {.point = point.point, .separation = point.separation, .normalImpulse = point.normalImpulse};
    }

    event.pointCount = static_cast<std::uint8_t>(value.points.size());
    return event;
}

Simulation3DClient::BodyOptions ContractTypes3D::toContract(const Body3D::Options& value) {
    return {
        .type = toEnum<Simulation3DClient::BodyType>(value.type),
        .shape = ContractShape3D::clientOf(value.shape),
        .position = value.position,
        .rotation = value.rotation,
        .linearVelocity = value.linearVelocity,
        .angularVelocity = value.angularVelocity,
        .motionQuality = toEnum<Simulation3DClient::MotionQuality>(value.motionQuality),
        .locks = toContract(value.locks),
        .hasMass = value.mass.has_value(),
        .mass = value.mass.value_or(0.0F),
        .hasInertia = value.inertia.has_value(),
        .inertia = value.inertia.value_or(math::Vec3{}),
        .hasCenterOfMass = value.centerOfMass.has_value(),
        .centerOfMass = value.centerOfMass.value_or(math::Vec3{}),
        .linearDamping = value.linearDamping,
        .angularDamping = value.angularDamping,
        .gravityScale = value.gravityScale,
        .maxLinearSpeed = value.maxLinearSpeed,
        .maxAngularSpeed = value.maxAngularSpeed,
        .friction = value.friction,
        .restitution = value.restitution,
        .frictionCombine = toEnum<Simulation3DClient::CombineRule>(value.frictionCombine),
        .restitutionCombine = toEnum<Simulation3DClient::CombineRule>(value.restitutionCombine),
        .sleepEnabled = value.sleepEnabled,
        .sensor = value.sensor,
        .collideWithStatic = value.collideWithStatic,
        .enhancedInternalEdgeRemoval = value.enhancedInternalEdgeRemoval.value_or(false),
        .enabled = value.enabled,
        .filter = toContract(value.filter),
        .events = toContract(value.events),
        .next = value.next,
    };
}

// The world set the internal edge removal of every body it hands a simulation, so it crosses as a plain flag.
Body3D::Options ContractTypes3D::fromContract(const Simulation3DClient::BodyOptions& value) {
    Body3D::Options options;
    options.type = toEnum<Body3D::Type>(value.type);
    options.shape = LentShape3D::find(value.shape);
    options.position = value.position;
    options.rotation = value.rotation;
    options.linearVelocity = value.linearVelocity;
    options.angularVelocity = value.angularVelocity;
    options.motionQuality = toEnum<Body3D::MotionQuality>(value.motionQuality);
    options.locks = fromContract(value.locks);
    options.mass = value.hasMass ? std::optional<float>(value.mass) : std::nullopt;
    options.inertia = value.hasInertia ? std::optional<math::Vec3>(value.inertia) : std::nullopt;
    options.centerOfMass = value.hasCenterOfMass ? std::optional<math::Vec3>(value.centerOfMass) : std::nullopt;
    options.linearDamping = value.linearDamping;
    options.angularDamping = value.angularDamping;
    options.gravityScale = value.gravityScale;
    options.maxLinearSpeed = value.maxLinearSpeed;
    options.maxAngularSpeed = value.maxAngularSpeed;
    options.friction = value.friction;
    options.restitution = value.restitution;
    options.frictionCombine = toEnum<Body3D::CombineRule>(value.frictionCombine);
    options.restitutionCombine = toEnum<Body3D::CombineRule>(value.restitutionCombine);
    options.sleepEnabled = value.sleepEnabled;
    options.sensor = value.sensor;
    options.collideWithStatic = value.collideWithStatic;
    options.enhancedInternalEdgeRemoval = value.enhancedInternalEdgeRemoval;
    options.enabled = value.enabled;
    options.filter = fromContract(value.filter);
    options.events = fromContract(value.events);
    options.next = value.next;
    return options;
}

CharacterMotion3DClient::Options ContractTypes3D::toContract(const Character3D::Options& value) {
    return {
        .shape = ContractShape3D::clientOf(value.shape),
        .position = value.position,
        .rotation = value.rotation,
        .up = value.up,
        .maxSlopeAngle = value.maxSlopeAngle,
        .stepHeight = value.stepHeight,
        .floorDistance = value.floorDistance,
        .mass = value.mass,
        .strength = value.strength,
        .padding = value.padding,
        .recoverySpeed = value.recoverySpeed,
        .predictiveDistance = value.predictiveDistance,
        .gravity = value.gravity,
        .category = value.category,
        .mask = value.mask,
        .innerBody = value.innerBody,
        .innerShape = ContractShape3D::clientOf(value.innerShape),
        .enabled = value.enabled,
    };
}

Character3D::Options ContractTypes3D::fromContract(const CharacterMotion3DClient::Options& value) {
    return {
        .shape = LentShape3D::find(value.shape),
        .position = value.position,
        .rotation = value.rotation,
        .up = value.up,
        .maxSlopeAngle = value.maxSlopeAngle,
        .stepHeight = value.stepHeight,
        .floorDistance = value.floorDistance,
        .mass = value.mass,
        .strength = value.strength,
        .padding = value.padding,
        .recoverySpeed = value.recoverySpeed,
        .predictiveDistance = value.predictiveDistance,
        .gravity = value.gravity,
        .category = value.category,
        .mask = value.mask,
        .innerBody = value.innerBody,
        .innerShape = LentShape3D::find(value.innerShape),
        .enabled = value.enabled,
    };
}

RigidCharacterMotion3DClient::Options ContractTypes3D::toContract(const RigidCharacter3D::Options& value) {
    return {
        .shape = ContractShape3D::clientOf(value.shape),
        .position = value.position,
        .rotation = value.rotation,
        .up = value.up,
        .maxSlopeAngle = value.maxSlopeAngle,
        .mass = value.mass,
        .friction = value.friction,
        .gravityScale = value.gravityScale,
        .category = value.category,
        .mask = value.mask,
    };
}

RigidCharacter3D::Options ContractTypes3D::fromContract(const RigidCharacterMotion3DClient::Options& value) {
    return {
        .shape = LentShape3D::find(value.shape),
        .position = value.position,
        .rotation = value.rotation,
        .up = value.up,
        .maxSlopeAngle = value.maxSlopeAngle,
        .mass = value.mass,
        .friction = value.friction,
        .gravityScale = value.gravityScale,
        .category = value.category,
        .mask = value.mask,
    };
}

Simulation3DClient::SoftBodyOptions ContractTypes3D::toContract(const SoftBody3D::Options& value) {
    return {
        .shape = ContractSoftBodyShape3D::clientOf(value.shape),
        .position = value.position,
        .rotation = value.rotation,
        .iterations = value.iterations,
        .pressure = value.pressure,
        .linearDamping = value.linearDamping,
        .maxLinearSpeed = value.maxLinearSpeed,
        .gravityScale = value.gravityScale,
        .friction = value.friction,
        .restitution = value.restitution,
        .vertexRadius = value.vertexRadius,
        .sleepEnabled = value.sleepEnabled,
        .doubleSided = value.doubleSided,
        .filter = toContract(value.filter),
    };
}

SoftBody3D::Options ContractTypes3D::fromContract(const Simulation3DClient::SoftBodyOptions& value) {
    return {
        .shape = LentSoftBodyShape3D::find(value.shape),
        .position = value.position,
        .rotation = value.rotation,
        .iterations = value.iterations,
        .pressure = value.pressure,
        .linearDamping = value.linearDamping,
        .maxLinearSpeed = value.maxLinearSpeed,
        .gravityScale = value.gravityScale,
        .friction = value.friction,
        .restitution = value.restitution,
        .vertexRadius = value.vertexRadius,
        .sleepEnabled = value.sleepEnabled,
        .doubleSided = value.doubleSided,
        .filter = fromContract(value.filter),
    };
}

WheeledVehicleMotion3DClient::VehicleEngine ContractTypes3D::toContract(const VehicleEngine3D& value) noexcept {
    return {.maxTorque = value.maxTorque, .minRPM = value.minRPM, .maxRPM = value.maxRPM, .inertia = value.inertia, .angularDamping = value.angularDamping};
}

VehicleEngine3D ContractTypes3D::fromContract(const WheeledVehicleMotion3DClient::VehicleEngine& value) noexcept {
    return {.maxTorque = value.maxTorque, .minRPM = value.minRPM, .maxRPM = value.maxRPM, .inertia = value.inertia, .angularDamping = value.angularDamping};
}

WheeledVehicleMotion3DClient::Gearbox ContractTypes3D::toContract(const VehicleGearbox3D& value) noexcept {
    return {
        .mode = toEnum<WheeledVehicleMotion3DClient::GearboxMode>(value.mode),
        .gearRatios = value.gearRatios,
        .reverseGearRatios = value.reverseGearRatios,
        .switchTime = value.switchTime,
        .clutchReleaseTime = value.clutchReleaseTime,
        .switchLatency = value.switchLatency,
        .shiftUpRPM = value.shiftUpRPM,
        .shiftDownRPM = value.shiftDownRPM,
        .clutchStrength = value.clutchStrength,
    };
}

VehicleGearbox3D ContractTypes3D::fromContract(const WheeledVehicleMotion3DClient::Gearbox& value) {
    return {
        .mode = toEnum<VehicleGearbox3D::Mode>(value.mode),
        .gearRatios = std::vector<float>(value.gearRatios.begin(), value.gearRatios.end()),
        .reverseGearRatios = std::vector<float>(value.reverseGearRatios.begin(), value.reverseGearRatios.end()),
        .switchTime = value.switchTime,
        .clutchReleaseTime = value.clutchReleaseTime,
        .switchLatency = value.switchLatency,
        .shiftUpRPM = value.shiftUpRPM,
        .shiftDownRPM = value.shiftDownRPM,
        .clutchStrength = value.clutchStrength,
    };
}

std::optional<std::size_t> ContractTypes3D::toWheel(std::int32_t value) noexcept {
    return value < 0 ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(value));
}

std::int32_t ContractTypes3D::fromWheel(std::optional<std::size_t> value) noexcept {
    return value ? static_cast<std::int32_t>(*value) : -1;
}

// The curves of friction of every wheel go into one list that holds them all before any wheel points into it, so no wheel points into storage that moved.
template <typename Crossing> Crossing ContractTypes3D::toVehicle(const WheeledVehicle3D::Options& value, WheeledLists& lists) {
    std::size_t frictionPoints = 0;
    for (const WheeledVehicle3D::Wheel& wheel : value.wheels) {
        frictionPoints += wheel.longitudinalFriction.size() + wheel.lateralFriction.size();
    }

    lists.friction.clear();
    lists.friction.reserve(frictionPoints);
    lists.wheels.clear();
    for (const WheeledVehicle3D::Wheel& wheel : value.wheels) {
        const std::size_t longitudinal = lists.friction.size();
        for (const math::Vec2 point : wheel.longitudinalFriction) {
            lists.friction.push_back(core::ContractValues::toC(point));
        }

        const std::size_t lateral = lists.friction.size();
        for (const math::Vec2 point : wheel.lateralFriction) {
            lists.friction.push_back(core::ContractValues::toC(point));
        }

        const WheeledVehicleMotion3DClient::Wheel crossing{
            .position = wheel.position,
            .suspensionDirection = wheel.suspensionDirection,
            .steeringAxis = wheel.steeringAxis,
            .up = wheel.up,
            .forward = wheel.forward,
            .suspensionMinLength = wheel.suspensionMinLength,
            .suspensionMaxLength = wheel.suspensionMaxLength,
            .suspensionFrequency = wheel.suspensionFrequency,
            .suspensionDamping = wheel.suspensionDamping,
            .radius = wheel.radius,
            .width = wheel.width,
            .maxSteerAngle = wheel.maxSteerAngle,
            .maxBrakeTorque = wheel.maxBrakeTorque,
            .maxHandBrakeTorque = wheel.maxHandBrakeTorque,
            .longitudinalFriction = std::span(lists.friction).subspan(longitudinal, wheel.longitudinalFriction.size()),
            .lateralFriction = std::span(lists.friction).subspan(lateral, wheel.lateralFriction.size()),
        };
        lists.wheels.push_back(WheeledVehicleMotion3DClient::Wheel::toC(crossing));
    }

    lists.differentials.clear();
    for (const WheeledVehicle3D::Differential& differential : value.differentials) {
        const WheeledVehicleMotion3DClient::Differential crossing{
            .leftWheel = fromWheel(differential.leftWheel),
            .rightWheel = fromWheel(differential.rightWheel),
            .ratio = differential.ratio,
            .leftRightSplit = differential.leftRightSplit,
            .limitedSlipRatio = differential.limitedSlipRatio,
            .engineTorqueRatio = differential.engineTorqueRatio,
        };
        lists.differentials.push_back(WheeledVehicleMotion3DClient::Differential::toC(crossing));
    }

    lists.antiRollBars.clear();
    for (const WheeledVehicle3D::AntiRollBar& bar : value.antiRollBars) {
        const WheeledVehicleMotion3DClient::AntiRollBar crossing{.leftWheel = static_cast<std::uint32_t>(bar.leftWheel), .rightWheel = static_cast<std::uint32_t>(bar.rightWheel), .stiffness = bar.stiffness};
        lists.antiRollBars.push_back(WheeledVehicleMotion3DClient::AntiRollBar::toC(crossing));
    }

    const WheeledVehicle3D::Lean lean = value.lean.value_or(WheeledVehicle3D::Lean{});
    return {
        .position = value.position,
        .rotation = value.rotation,
        .mass = value.mass,
        .hasCenterOfMass = value.centerOfMass.has_value(),
        .centerOfMass = value.centerOfMass.value_or(math::Vec3{}),
        .category = value.category,
        .mask = value.mask,
        .up = value.up,
        .forward = value.forward,
        .maxPitchRollAngle = value.maxPitchRollAngle,
        .wheels = lists.wheels,
        .engine = toContract(value.engine),
        .gearbox = toContract(value.gearbox),
        .differentials = lists.differentials,
        .differentialLimitedSlipRatio = value.differentialLimitedSlipRatio,
        .antiRollBars = lists.antiRollBars,
        .hasLean = value.lean.has_value(),
        .lean = {.maxAngle = lean.maxAngle, .springConstant = lean.springConstant, .springDamping = lean.springDamping},
        .steeringSpeed = value.steeringSpeed,
        .highSpeedLock = value.highSpeedLock,
        .highSpeed = value.highSpeed,
        .tractionControl = value.tractionControl,
    };
}

template <typename Crossing> WheeledVehicle3D::Options ContractTypes3D::fromWheeled(const Crossing& value) {
    WheeledVehicle3D::Options options;
    options.position = value.position;
    options.rotation = value.rotation;
    options.mass = value.mass;
    options.centerOfMass = value.hasCenterOfMass ? std::optional<math::Vec3>(value.centerOfMass) : std::nullopt;
    options.category = value.category;
    options.mask = value.mask;
    options.up = value.up;
    options.forward = value.forward;
    options.maxPitchRollAngle = value.maxPitchRollAngle;
    for (const HaylenPhysics3DWheeledVehicleMotion3DWheel& item : value.wheels) {
        const WheeledVehicleMotion3DClient::Wheel wheel = WheeledVehicleMotion3DClient::Wheel::fromC(item);
        WheeledVehicle3D::Wheel received{
            .position = wheel.position,
            .suspensionDirection = wheel.suspensionDirection,
            .steeringAxis = wheel.steeringAxis,
            .up = wheel.up,
            .forward = wheel.forward,
            .suspensionMinLength = wheel.suspensionMinLength,
            .suspensionMaxLength = wheel.suspensionMaxLength,
            .suspensionFrequency = wheel.suspensionFrequency,
            .suspensionDamping = wheel.suspensionDamping,
            .radius = wheel.radius,
            .width = wheel.width,
            .maxSteerAngle = wheel.maxSteerAngle,
            .maxBrakeTorque = wheel.maxBrakeTorque,
            .maxHandBrakeTorque = wheel.maxHandBrakeTorque,
            .longitudinalFriction = {},
            .lateralFriction = {},
        };
        for (const HaylenVec2 point : wheel.longitudinalFriction) {
            received.longitudinalFriction.push_back(core::ContractValues::fromC(point));
        }

        for (const HaylenVec2 point : wheel.lateralFriction) {
            received.lateralFriction.push_back(core::ContractValues::fromC(point));
        }

        options.wheels.push_back(std::move(received));
    }

    options.engine = fromContract(value.engine);
    options.gearbox = fromContract(value.gearbox);
    for (const HaylenPhysics3DWheeledVehicleMotion3DDifferential& item : value.differentials) {
        const WheeledVehicleMotion3DClient::Differential differential = WheeledVehicleMotion3DClient::Differential::fromC(item);
        options.differentials.push_back({
            .leftWheel = toWheel(differential.leftWheel),
            .rightWheel = toWheel(differential.rightWheel),
            .ratio = differential.ratio,
            .leftRightSplit = differential.leftRightSplit,
            .limitedSlipRatio = differential.limitedSlipRatio,
            .engineTorqueRatio = differential.engineTorqueRatio,
        });
    }

    options.differentialLimitedSlipRatio = value.differentialLimitedSlipRatio;
    for (const HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar& item : value.antiRollBars) {
        const WheeledVehicleMotion3DClient::AntiRollBar bar = WheeledVehicleMotion3DClient::AntiRollBar::fromC(item);
        options.antiRollBars.push_back({.leftWheel = bar.leftWheel, .rightWheel = bar.rightWheel, .stiffness = bar.stiffness});
    }

    options.lean = value.hasLean ? std::optional<WheeledVehicle3D::Lean>({.maxAngle = value.lean.maxAngle, .springConstant = value.lean.springConstant, .springDamping = value.lean.springDamping}) : std::nullopt;
    options.steeringSpeed = value.steeringSpeed;
    options.highSpeedLock = value.highSpeedLock;
    options.highSpeed = value.highSpeed;
    options.tractionControl = value.tractionControl;
    return options;
}

template <typename Crossing> Crossing ContractTypes3D::toVehicle(const TrackedVehicle3D::Options& value, TrackedLists& lists) {
    lists.wheels.clear();
    for (const TrackedVehicle3D::Wheel& wheel : value.wheels) {
        const TrackedVehicleMotion3DClient::Wheel crossing{
            .position = wheel.position,
            .suspensionDirection = wheel.suspensionDirection,
            .up = wheel.up,
            .forward = wheel.forward,
            .suspensionMinLength = wheel.suspensionMinLength,
            .suspensionMaxLength = wheel.suspensionMaxLength,
            .suspensionFrequency = wheel.suspensionFrequency,
            .suspensionDamping = wheel.suspensionDamping,
            .radius = wheel.radius,
            .width = wheel.width,
            .longitudinalFriction = wheel.longitudinalFriction,
            .lateralFriction = wheel.lateralFriction,
        };
        lists.wheels.push_back(TrackedVehicleMotion3DClient::Wheel::toC(crossing));
    }

    lists.leftWheels.assign(value.leftTrack.wheels.size(), 0);
    std::ranges::transform(value.leftTrack.wheels, lists.leftWheels.begin(), [](std::size_t wheel) { return static_cast<std::uint32_t>(wheel); });
    lists.rightWheels.assign(value.rightTrack.wheels.size(), 0);
    std::ranges::transform(value.rightTrack.wheels, lists.rightWheels.begin(), [](std::size_t wheel) { return static_cast<std::uint32_t>(wheel); });

    const TrackedVehicle3D::Track& left = value.leftTrack;
    const TrackedVehicle3D::Track& right = value.rightTrack;
    return {
        .position = value.position,
        .rotation = value.rotation,
        .mass = value.mass,
        .hasCenterOfMass = value.centerOfMass.has_value(),
        .centerOfMass = value.centerOfMass.value_or(math::Vec3{}),
        .category = value.category,
        .mask = value.mask,
        .up = value.up,
        .forward = value.forward,
        .maxPitchRollAngle = value.maxPitchRollAngle,
        .wheels = lists.wheels,
        .leftTrack = {.wheels = lists.leftWheels, .drivenWheel = static_cast<std::uint32_t>(left.drivenWheel), .inertia = left.inertia, .angularDamping = left.angularDamping, .maxBrakeTorque = left.maxBrakeTorque, .differentialRatio = left.differentialRatio},
        .rightTrack = {.wheels = lists.rightWheels, .drivenWheel = static_cast<std::uint32_t>(right.drivenWheel), .inertia = right.inertia, .angularDamping = right.angularDamping, .maxBrakeTorque = right.maxBrakeTorque, .differentialRatio = right.differentialRatio},
        .engine = toContract(value.engine),
        .gearbox = toContract(value.gearbox),
    };
}

template <typename Crossing> TrackedVehicle3D::Options ContractTypes3D::fromTracked(const Crossing& value) {
    TrackedVehicle3D::Options options;
    options.position = value.position;
    options.rotation = value.rotation;
    options.mass = value.mass;
    options.centerOfMass = value.hasCenterOfMass ? std::optional<math::Vec3>(value.centerOfMass) : std::nullopt;
    options.category = value.category;
    options.mask = value.mask;
    options.up = value.up;
    options.forward = value.forward;
    options.maxPitchRollAngle = value.maxPitchRollAngle;
    for (const HaylenPhysics3DTrackedVehicleMotion3DWheel& item : value.wheels) {
        const TrackedVehicleMotion3DClient::Wheel wheel = TrackedVehicleMotion3DClient::Wheel::fromC(item);
        options.wheels.push_back({
            .position = wheel.position,
            .suspensionDirection = wheel.suspensionDirection,
            .up = wheel.up,
            .forward = wheel.forward,
            .suspensionMinLength = wheel.suspensionMinLength,
            .suspensionMaxLength = wheel.suspensionMaxLength,
            .suspensionFrequency = wheel.suspensionFrequency,
            .suspensionDamping = wheel.suspensionDamping,
            .radius = wheel.radius,
            .width = wheel.width,
            .longitudinalFriction = wheel.longitudinalFriction,
            .lateralFriction = wheel.lateralFriction,
        });
    }

    const TrackedVehicleMotion3DClient::Track& left = value.leftTrack;
    const TrackedVehicleMotion3DClient::Track& right = value.rightTrack;
    options.leftTrack = {.wheels = std::vector<std::size_t>(left.wheels.begin(), left.wheels.end()), .drivenWheel = left.drivenWheel, .inertia = left.inertia, .angularDamping = left.angularDamping, .maxBrakeTorque = left.maxBrakeTorque, .differentialRatio = left.differentialRatio};
    options.rightTrack = {.wheels = std::vector<std::size_t>(right.wheels.begin(), right.wheels.end()), .drivenWheel = right.drivenWheel, .inertia = right.inertia, .angularDamping = right.angularDamping, .maxBrakeTorque = right.maxBrakeTorque, .differentialRatio = right.differentialRatio};
    options.engine = fromContract(value.engine);
    options.gearbox = fromContract(value.gearbox);
    return options;
}

WheeledVehicleMotion3DClient::Options ContractTypes3D::toContract(const WheeledVehicle3D::Options& value, WheeledLists& lists) {
    auto options = toVehicle<WheeledVehicleMotion3DClient::Options>(value, lists);
    options.shape = ContractShape3D::clientOf(value.shape);
    return options;
}

WheeledVehicle3D::Options ContractTypes3D::fromContract(const WheeledVehicleMotion3DClient::Options& value) {
    WheeledVehicle3D::Options options = fromWheeled(value);
    options.shape = LentShape3D::find(value.shape);
    return options;
}

TrackedVehicleMotion3DClient::Options ContractTypes3D::toContract(const TrackedVehicle3D::Options& value, TrackedLists& lists) {
    auto options = toVehicle<TrackedVehicleMotion3DClient::Options>(value, lists);
    options.shape = ContractShape3D::clientOf(value.shape);
    return options;
}

TrackedVehicle3D::Options ContractTypes3D::fromContract(const TrackedVehicleMotion3DClient::Options& value) {
    TrackedVehicle3D::Options options = fromTracked(value);
    options.shape = LentShape3D::find(value.shape);
    return options;
}

Vehicles3DClient::WheeledOptions ContractTypes3D::toShapeless(const WheeledVehicle3D::Options& value, WheeledLists& lists) {
    return toVehicle<Vehicles3DClient::WheeledOptions>(value, lists);
}

WheeledVehicle3D::Options ContractTypes3D::fromShapeless(const Vehicles3DClient::WheeledOptions& value) {
    return fromWheeled(value);
}

Vehicles3DClient::TrackedOptions ContractTypes3D::toShapeless(const TrackedVehicle3D::Options& value, TrackedLists& lists) {
    return toVehicle<Vehicles3DClient::TrackedOptions>(value, lists);
}

TrackedVehicle3D::Options ContractTypes3D::fromShapeless(const Vehicles3DClient::TrackedOptions& value) {
    return fromTracked(value);
}

std::vector<math::Vec3> ContractTypes3D::fromContract(std::span<const HaylenVec3> points) {
    std::vector<math::Vec3> converted;
    converted.reserve(points.size());
    for (const HaylenVec3 point : points) {
        converted.push_back(core::ContractValues::fromC(point));
    }

    return converted;
}

void ContractTypes3D::appendPoints(std::span<const math::Vec3> points, std::vector<HaylenVec3>& target) {
    for (const math::Vec3 point : points) {
        target.push_back(core::ContractValues::toC(point));
    }
}

// Each kind of geometry fills the fields that it has, and the others keep their zeros.
Backend3DClient::ShapeSettings ContractTypes3D::toContract(const CollisionShape3D::Settings& value, ShapeLists& lists) {
    lists.points.clear();
    lists.children.clear();
    Backend3DClient::ShapeSettings settings{.kind = toEnum<Backend3DClient::ShapeKind>(static_cast<CollisionShape3D::Kind>(value.geometry.index())), .density = value.density};

    // clang-format off
    const auto children = [&lists, &settings](const std::vector<CollisionShape3D::Child>& list) {
        for (const CollisionShape3D::Child& child : list) {
            lists.children.push_back(ShapeChild3D::toC({.shape = ContractShape3D::clientOf(child.shape), .position = child.position, .rotation = child.rotation}));
        }

        settings.children = lists.children;
    };
    // clang-format on

    if (const auto* sphere = std::get_if<CollisionShape3D::Sphere>(&value.geometry)) {
        settings.radius = sphere->radius;
    } else if (const auto* box = std::get_if<CollisionShape3D::Box>(&value.geometry)) {
        settings.size = box->size;
        settings.hasConvexRadius = box->convexRadius.has_value();
        settings.convexRadius = box->convexRadius.value_or(0.0F);
    } else if (const auto* capsule = std::get_if<CollisionShape3D::Capsule>(&value.geometry)) {
        settings.height = capsule->height;
        settings.radius = capsule->radius;
    } else if (const auto* taperedCapsule = std::get_if<CollisionShape3D::TaperedCapsule>(&value.geometry)) {
        settings.height = taperedCapsule->height;
        settings.topRadius = taperedCapsule->topRadius;
        settings.bottomRadius = taperedCapsule->bottomRadius;
    } else if (const auto* cylinder = std::get_if<CollisionShape3D::Cylinder>(&value.geometry)) {
        settings.height = cylinder->height;
        settings.radius = cylinder->radius;
        settings.hasConvexRadius = cylinder->convexRadius.has_value();
        settings.convexRadius = cylinder->convexRadius.value_or(0.0F);
    } else if (const auto* taperedCylinder = std::get_if<CollisionShape3D::TaperedCylinder>(&value.geometry)) {
        settings.height = taperedCylinder->height;
        settings.topRadius = taperedCylinder->topRadius;
        settings.bottomRadius = taperedCylinder->bottomRadius;
        settings.hasConvexRadius = taperedCylinder->convexRadius.has_value();
        settings.convexRadius = taperedCylinder->convexRadius.value_or(0.0F);
    } else if (const auto* hull = std::get_if<CollisionShape3D::ConvexHull>(&value.geometry)) {
        appendPoints(hull->points, lists.points);
        settings.points = lists.points;
        settings.hasConvexRadius = true;
        settings.convexRadius = hull->convexRadius;
    } else if (const auto* mesh = std::get_if<CollisionShape3D::Mesh>(&value.geometry)) {
        settings.positions = mesh->positions;
        settings.indices = mesh->indices;
    } else if (const auto* field = std::get_if<CollisionShape3D::HeightField>(&value.geometry)) {
        settings.heights = field->heights;
        settings.sampleCount = field->sampleCount;
        settings.scale = field->scale;
        settings.offset = field->offset;
        settings.holes = field->holes;
    } else if (const auto* plane = std::get_if<CollisionShape3D::Plane>(&value.geometry)) {
        settings.normal = plane->normal;
        settings.distance = plane->distance;
        settings.halfExtent = plane->halfExtent;
    } else if (const auto* staticCompound = std::get_if<CollisionShape3D::StaticCompound>(&value.geometry)) {
        children(staticCompound->children);
    } else if (const auto* mutableCompound = std::get_if<CollisionShape3D::MutableCompound>(&value.geometry)) {
        children(mutableCompound->children);
    } else if (const auto* scaled = std::get_if<CollisionShape3D::Scaled>(&value.geometry)) {
        settings.shape = ContractShape3D::clientOf(scaled->shape);
        settings.scale = scaled->scale;
    } else if (const auto* moved = std::get_if<CollisionShape3D::OffsetCenterOfMass>(&value.geometry)) {
        settings.shape = ContractShape3D::clientOf(moved->shape);
        settings.offset = moved->offset;
    }

    return settings;
}

CollisionShape3D::Settings ContractTypes3D::fromContract(const Backend3DClient::ShapeSettings& value) {
    // clang-format off
    const auto children = [&value] {
        std::vector<CollisionShape3D::Child> list;
        list.reserve(value.children.size());
        for (const HaylenPhysics3DShapeChild3D& item : value.children) {
            const ShapeChild3D child = ShapeChild3D::fromC(item);
            list.push_back({.shape = LentShape3D::find(child.shape), .position = child.position, .rotation = child.rotation});
        }

        return list;
    };
    // clang-format on

    const std::optional<float> convexRadius = value.hasConvexRadius ? std::optional<float>(value.convexRadius) : std::nullopt;
    CollisionShape3D::Settings settings{.density = value.density};
    switch (toEnum<CollisionShape3D::Kind>(value.kind)) {
    case CollisionShape3D::Kind::Sphere:
        settings.geometry = CollisionShape3D::Sphere{.radius = value.radius};
        break;
    case CollisionShape3D::Kind::Box:
        settings.geometry = CollisionShape3D::Box{.size = value.size, .convexRadius = convexRadius};
        break;
    case CollisionShape3D::Kind::Capsule:
        settings.geometry = CollisionShape3D::Capsule{.height = value.height, .radius = value.radius};
        break;
    case CollisionShape3D::Kind::TaperedCapsule:
        settings.geometry = CollisionShape3D::TaperedCapsule{.height = value.height, .topRadius = value.topRadius, .bottomRadius = value.bottomRadius};
        break;
    case CollisionShape3D::Kind::Cylinder:
        settings.geometry = CollisionShape3D::Cylinder{.height = value.height, .radius = value.radius, .convexRadius = convexRadius};
        break;
    case CollisionShape3D::Kind::TaperedCylinder:
        settings.geometry = CollisionShape3D::TaperedCylinder{.height = value.height, .topRadius = value.topRadius, .bottomRadius = value.bottomRadius, .convexRadius = convexRadius};
        break;
    case CollisionShape3D::Kind::ConvexHull:
        settings.geometry = CollisionShape3D::ConvexHull{.points = fromContract(value.points), .convexRadius = convexRadius.value_or(CollisionShape3D::kDefaultConvexRadius)};
        break;
    case CollisionShape3D::Kind::Mesh:
        settings.geometry = CollisionShape3D::Mesh{.positions = std::vector<float>(value.positions.begin(), value.positions.end()), .indices = std::vector<std::uint32_t>(value.indices.begin(), value.indices.end())};
        break;
    case CollisionShape3D::Kind::HeightField:
        settings.geometry = CollisionShape3D::HeightField{
            .heights = std::vector<float>(value.heights.begin(), value.heights.end()),
            .sampleCount = value.sampleCount,
            .scale = value.scale,
            .offset = value.offset,
            .holes = std::vector<std::uint32_t>(value.holes.begin(), value.holes.end()),
        };
        break;
    case CollisionShape3D::Kind::Plane:
        settings.geometry = CollisionShape3D::Plane{.normal = value.normal, .distance = value.distance, .halfExtent = value.halfExtent};
        break;
    case CollisionShape3D::Kind::StaticCompound:
        settings.geometry = CollisionShape3D::StaticCompound{.children = children()};
        break;
    case CollisionShape3D::Kind::MutableCompound:
        settings.geometry = CollisionShape3D::MutableCompound{.children = children()};
        break;
    case CollisionShape3D::Kind::Scaled:
        settings.geometry = CollisionShape3D::Scaled{.shape = LentShape3D::find(value.shape), .scale = value.scale};
        break;
    case CollisionShape3D::Kind::OffsetCenterOfMass:
        settings.geometry = CollisionShape3D::OffsetCenterOfMass{.shape = LentShape3D::find(value.shape), .offset = value.offset};
        break;
    }

    return settings;
}

// The four weights of each skinned vertex live in a list that holds them all before any vertex points into it.
Backend3DClient::SoftBodyShapeSettings ContractTypes3D::toContract(const SoftBodyShape3D::Settings& value, SoftBodyShapeLists& lists) {
    lists.vertices.clear();
    appendPoints(value.vertices, lists.vertices);
    lists.faces.clear();
    for (const std::array<std::uint32_t, 3>& face : value.faces) {
        lists.faces.insert(lists.faces.end(), face.begin(), face.end());
    }

    lists.edges.clear();
    for (const SoftBodyShape3D::Edge& edge : value.edges) {
        lists.edges.push_back(Backend3DClient::Edge::toC({.first = edge.first, .second = edge.second, .bend = edge.bend}));
    }

    lists.tetrahedra.clear();
    for (const std::array<std::uint32_t, 4>& tetrahedron : value.tetrahedra) {
        lists.tetrahedra.insert(lists.tetrahedra.end(), tetrahedron.begin(), tetrahedron.end());
    }

    lists.inverseBinds.clear();
    for (const math::Mat4& bind : value.inverseBinds) {
        lists.inverseBinds.push_back(core::ContractValues::toC(bind));
    }

    lists.weights.assign(value.skinned.size(), {});
    lists.skinned.clear();
    for (std::size_t index = 0; index < value.skinned.size(); ++index) {
        const SoftBodyShape3D::SkinnedVertex& vertex = value.skinned[index];
        for (std::size_t weight = 0; weight < vertex.weights.size(); ++weight) {
            lists.weights[index][weight] = Backend3DClient::SkinWeight::toC({.joint = vertex.weights[weight].joint, .weight = vertex.weights[weight].weight});
        }

        const Backend3DClient::SkinnedVertex crossing{
            .vertex = vertex.vertex,
            .weights = lists.weights[index],
            .maxDistance = vertex.maxDistance,
            .hasBackStopDistance = vertex.backStopDistance.has_value(),
            .backStopDistance = vertex.backStopDistance.value_or(0.0F),
            .backStopRadius = vertex.backStopRadius,
        };
        lists.skinned.push_back(Backend3DClient::SkinnedVertex::toC(crossing));
    }

    return {
        .vertices = lists.vertices,
        .faces = lists.faces,
        .edges = lists.edges,
        .tetrahedra = lists.tetrahedra,
        .pinned = value.pinned,
        .mass = value.mass,
        .stretchCompliance = value.stretchCompliance,
        .shearCompliance = value.shearCompliance,
        .bend = toEnum<Backend3DClient::Bend>(value.bend),
        .bendCompliance = value.bendCompliance,
        .volumeCompliance = value.volumeCompliance,
        .tether = toEnum<Backend3DClient::Tether>(value.tether),
        .tetherStretch = value.tetherStretch,
        .inverseBinds = lists.inverseBinds,
        .skinned = lists.skinned,
    };
}

SoftBodyShape3D::Settings ContractTypes3D::fromContract(const Backend3DClient::SoftBodyShapeSettings& value) {
    if (value.faces.size() % 3 != 0) {
        throw std::invalid_argument(std::format("The faces of a template of soft bodies list three vertices each, and the plugin lists {} vertices.", value.faces.size()));
    }

    if (value.tetrahedra.size() % 4 != 0) {
        throw std::invalid_argument(std::format("The tetrahedra of a template of soft bodies list four vertices each, and the plugin lists {} vertices.", value.tetrahedra.size()));
    }

    SoftBodyShape3D::Settings settings;
    settings.vertices = fromContract(value.vertices);
    for (std::size_t index = 0; index < value.faces.size(); index += 3) {
        settings.faces.push_back({value.faces[index], value.faces[index + 1], value.faces[index + 2]});
    }

    for (const HaylenPhysics3DBackend3DEdge& item : value.edges) {
        const Backend3DClient::Edge edge = Backend3DClient::Edge::fromC(item);
        settings.edges.push_back({.first = edge.first, .second = edge.second, .bend = edge.bend});
    }

    for (std::size_t index = 0; index < value.tetrahedra.size(); index += 4) {
        settings.tetrahedra.push_back({value.tetrahedra[index], value.tetrahedra[index + 1], value.tetrahedra[index + 2], value.tetrahedra[index + 3]});
    }

    settings.pinned.assign(value.pinned.begin(), value.pinned.end());
    settings.mass = value.mass;
    settings.stretchCompliance = value.stretchCompliance;
    settings.shearCompliance = value.shearCompliance;
    settings.bend = toEnum<SoftBodyShape3D::Bend>(value.bend);
    settings.bendCompliance = value.bendCompliance;
    settings.volumeCompliance = value.volumeCompliance;
    settings.tether = toEnum<SoftBodyShape3D::Tether>(value.tether);
    settings.tetherStretch = value.tetherStretch;
    for (const HaylenMat4& bind : value.inverseBinds) {
        settings.inverseBinds.push_back(core::ContractValues::fromC(bind));
    }

    for (const HaylenPhysics3DBackend3DSkinnedVertex& item : value.skinned) {
        const Backend3DClient::SkinnedVertex vertex = Backend3DClient::SkinnedVertex::fromC(item);
        SoftBodyShape3D::SkinnedVertex received{.vertex = vertex.vertex, .maxDistance = vertex.maxDistance, .backStopRadius = vertex.backStopRadius};
        if (vertex.weights.size() > received.weights.size()) {
            throw std::invalid_argument(std::format("A skinned vertex of a template of soft bodies follows at most {} joints, and the plugin gives the vertex {} {}.", received.weights.size(), vertex.vertex, vertex.weights.size()));
        }

        for (std::size_t index = 0; index < vertex.weights.size(); ++index) {
            const Backend3DClient::SkinWeight weight = Backend3DClient::SkinWeight::fromC(vertex.weights[index]);
            received.weights[index] = {.joint = weight.joint, .weight = weight.weight};
        }

        received.backStopDistance = vertex.hasBackStopDistance ? std::optional<float>(vertex.backStopDistance) : std::nullopt;
        settings.skinned.push_back(received);
    }

    return settings;
}

// A spline crosses with the options that only its kind takes, so the other side builds it again exactly.
Simulation3DClient::JointOptions ContractTypes3D::toContract(Joint3D::Type type, Simulation3D::BodyId first, std::optional<Simulation3D::BodyId> second, const Joint3D::Options& value, JointLists& lists) {
    for (std::size_t index = 0; index < value.axes.size(); ++index) {
        lists.axes[index] = Simulation3DClient::AxisSettings::toC(toContract(value.axes[index]));
    }

    lists.pathPoints.clear();
    Simulation3DClient::Spline path{};
    if (value.path) {
        appendPoints(value.path->getPoints(), lists.pathPoints);
        path = {
            .kind = toEnum<Simulation3DClient::SplineKind>(value.path->getKind()),
            .points = lists.pathPoints,
            .closed = value.path->isClosed(),
            .alpha = value.path->getAlpha(),
            .tension = value.path->getTension(),
            .degree = value.path->getDegree(),
            .weights = value.path->getWeights(),
            .knots = value.path->getKnots(),
        };
    }

    return {
        .type = toEnum<Simulation3DClient::JointType>(type),
        .first = first,
        .second = second.value_or(0),
        .point = value.point,
        .hasSecondPoint = value.secondPoint.has_value(),
        .secondPoint = value.secondPoint.value_or(math::Vec3{}),
        .axis = value.axis,
        .normal = value.normal,
        .secondAxis = value.secondAxis,
        .hasLower = value.lower.has_value(),
        .lower = value.lower.value_or(0.0F),
        .hasUpper = value.upper.has_value(),
        .upper = value.upper.value_or(0.0F),
        .limitSpring = toContract(value.limitSpring),
        .friction = value.friction,
        .halfConeAngle = value.halfConeAngle,
        .planeHalfConeAngle = value.planeHalfConeAngle,
        .motor = toContract(value.motor),
        .swingMotor = toContract(value.swingMotor),
        .targetRotation = value.targetRotation,
        .targetAngularVelocity = value.targetAngularVelocity,
        .axes = lists.axes,
        .hasPath = value.path.has_value(),
        .path = path,
        .pathRotation = toEnum<Simulation3DClient::PathRotation>(value.pathRotation),
        .pathFraction = value.pathFraction,
        .ratio = value.ratio,
        .firstJoint = value.joints[0].getId(),
        .secondJoint = value.joints[1].getId(),
        .fixedPoint = value.fixedPoint,
        .secondFixedPoint = value.secondFixedPoint,
        .priority = value.priority,
        .velocitySteps = value.velocitySteps,
        .positionSteps = value.positionSteps,
        .collideConnected = value.collideConnected,
        .enabled = value.enabled,
        .hasBreakForce = value.breakForce.has_value(),
        .breakForce = value.breakForce.value_or(0.0F),
        .hasBreakTorque = value.breakTorque.has_value(),
        .breakTorque = value.breakTorque.value_or(0.0F),
    };
}

Joint3D::Options ContractTypes3D::fromContract(const Simulation3DClient::JointOptions& value) {
    Joint3D::Options options;
    if (!value.axes.empty() && value.axes.size() != options.axes.size()) {
        throw std::invalid_argument(std::format("A joint lists the settings of its {} axes, and the plugin lists {}.", options.axes.size(), value.axes.size()));
    }

    for (std::size_t index = 0; index < value.axes.size(); ++index) {
        options.axes[index] = fromContract(Simulation3DClient::AxisSettings::fromC(value.axes[index]));
    }

    if (value.hasPath) {
        const Simulation3DClient::Spline& path = value.path;
        math::Spline3D::Options spline{.kind = toEnum<math::Spline3D::Kind>(path.kind), .closed = path.closed};
        if (spline.kind == math::Spline3D::Kind::CatmullRom) {
            spline.alpha = path.alpha;
            spline.tension = path.tension;
        }

        if (spline.kind == math::Spline3D::Kind::Nurbs) {
            spline.weights.assign(path.weights.begin(), path.weights.end());
            spline.knots.assign(path.knots.begin(), path.knots.end());
            spline.degree = path.degree;
        }

        options.path.emplace(fromContract(path.points), spline);
    }

    options.point = value.point;
    options.secondPoint = value.hasSecondPoint ? std::optional<math::Vec3>(value.secondPoint) : std::nullopt;
    options.axis = value.axis;
    options.normal = value.normal;
    options.secondAxis = value.secondAxis;
    options.lower = value.hasLower ? std::optional<float>(value.lower) : std::nullopt;
    options.upper = value.hasUpper ? std::optional<float>(value.upper) : std::nullopt;
    options.limitSpring = fromContract(value.limitSpring);
    options.friction = value.friction;
    options.halfConeAngle = value.halfConeAngle;
    options.planeHalfConeAngle = value.planeHalfConeAngle;
    options.motor = fromContract(value.motor);
    options.swingMotor = fromContract(value.swingMotor);
    options.targetRotation = value.targetRotation;
    options.targetAngularVelocity = value.targetAngularVelocity;
    options.pathRotation = toEnum<Joint3D::PathRotation>(value.pathRotation);
    options.pathFraction = value.pathFraction;
    options.ratio = value.ratio;
    options.joints = {Joint3D(nullptr, 0, value.firstJoint), Joint3D(nullptr, 0, value.secondJoint)};
    options.fixedPoint = value.fixedPoint;
    options.secondFixedPoint = value.secondFixedPoint;
    options.priority = value.priority;
    options.velocitySteps = value.velocitySteps;
    options.positionSteps = value.positionSteps;
    options.collideConnected = value.collideConnected;
    options.enabled = value.enabled;
    options.breakForce = value.hasBreakForce ? std::optional<float>(value.breakForce) : std::nullopt;
    options.breakTorque = value.hasBreakTorque ? std::optional<float>(value.breakTorque) : std::nullopt;
    return options;
}

} // namespace haylen::physics3d
