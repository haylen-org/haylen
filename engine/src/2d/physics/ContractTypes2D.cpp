#include "2d/physics/ContractTypes2D.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <stdexcept>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics2d {

HaylenSink ContractTypes2D::appendBytesTo(std::vector<std::byte>& bytes) noexcept {
    return {.write = &ContractTypes2D::appendBytes, .user = &bytes};
}

void ContractTypes2D::writeBytes(HaylenSink sink, std::span<const std::byte> bytes) {
    write(sink, StatePiece2D{.data = bytes});
}

Simulation2DClient::Settings ContractTypes2D::toContract(const WorldSettings2D& value) noexcept {
    return {
        .gravity = value.gravity,
        .pixelsPerMeter = value.pixelsPerMeter,
        .subSteps = value.subSteps,
        .threads = value.threads,
        .continuous = value.continuous,
        .sleepEnabled = value.sleepEnabled,
        .interpolate = value.interpolate,
        .contactHertz = value.contactHertz,
        .contactDampingRatio = value.contactDampingRatio,
        .contactPushSpeed = toSpeed(value.contactPushSpeed),
        .maxLinearSpeed = toSpeed(value.maxLinearSpeed),
        .restitutionThreshold = toSpeed(value.restitutionThreshold),
        .hitThreshold = toSpeed(value.hitThreshold),
    };
}

WorldSettings2D ContractTypes2D::fromContract(const Simulation2DClient::Settings& value) noexcept {
    WorldSettings2D settings;
    settings.gravity = value.gravity;
    settings.pixelsPerMeter = value.pixelsPerMeter;
    settings.subSteps = value.subSteps;
    settings.threads = value.threads;
    settings.continuous = value.continuous;
    settings.sleepEnabled = value.sleepEnabled;
    settings.interpolate = value.interpolate;
    settings.contactHertz = value.contactHertz;
    settings.contactDampingRatio = value.contactDampingRatio;
    settings.contactPushSpeed = fromSpeed(value.contactPushSpeed);
    settings.maxLinearSpeed = fromSpeed(value.maxLinearSpeed);
    settings.restitutionThreshold = fromSpeed(value.restitutionThreshold);
    settings.hitThreshold = fromSpeed(value.hitThreshold);
    return settings;
}

Simulation2DClient::Stats ContractTypes2D::toContract(const WorldStats2D& value) noexcept {
    return {
        .bodies = value.bodies,
        .activeBodies = value.activeBodies,
        .shapes = value.shapes,
        .contacts = value.contacts,
        .joints = value.joints,
        .islands = value.islands,
        .stepMilliseconds = value.stepMilliseconds,
        .collideMilliseconds = value.collideMilliseconds,
        .solveMilliseconds = value.solveMilliseconds,
        .continuousMilliseconds = value.continuousMilliseconds,
        .sleepMilliseconds = value.sleepMilliseconds,
        .hookMilliseconds = value.hookMilliseconds,
    };
}

WorldStats2D ContractTypes2D::fromContract(const Simulation2DClient::Stats& value) noexcept {
    return {
        .bodies = value.bodies,
        .activeBodies = value.activeBodies,
        .shapes = value.shapes,
        .contacts = value.contacts,
        .joints = value.joints,
        .islands = value.islands,
        .stepMilliseconds = value.stepMilliseconds,
        .collideMilliseconds = value.collideMilliseconds,
        .solveMilliseconds = value.solveMilliseconds,
        .continuousMilliseconds = value.continuousMilliseconds,
        .sleepMilliseconds = value.sleepMilliseconds,
        .hookMilliseconds = value.hookMilliseconds,
    };
}

Simulation2DClient::BodyTransform ContractTypes2D::toContract(const Body2D::Transform& value) noexcept {
    return {.position = value.position, .rotation = value.rotation};
}

Body2D::Transform ContractTypes2D::fromContract(const Simulation2DClient::BodyTransform& value) noexcept {
    return {.position = value.position, .rotation = value.rotation};
}

Simulation2DClient::Events ContractTypes2D::toContract(const Body2D::Events& value) noexcept {
    return {.contact = value.contact, .persist = value.persist, .hit = value.hit, .sensor = value.sensor, .sleep = value.sleep};
}

Body2D::Events ContractTypes2D::fromContract(const Simulation2DClient::Events& value) noexcept {
    return {.contact = value.contact, .persist = value.persist, .hit = value.hit, .sensor = value.sensor, .sleep = value.sleep};
}

Simulation2DClient::MotionLocks ContractTypes2D::toContract(const Body2D::MotionLocks& value) noexcept {
    return {.x = value.x, .y = value.y, .rotation = value.rotation};
}

Body2D::MotionLocks ContractTypes2D::fromContract(const Simulation2DClient::MotionLocks& value) noexcept {
    return {.x = value.x, .y = value.y, .rotation = value.rotation};
}

Simulation2DClient::MassData ContractTypes2D::toContract(const Body2D::MassData& value) noexcept {
    return {.mass = value.mass, .centerOfMass = value.center, .inertia = value.inertia};
}

Body2D::MassData ContractTypes2D::fromContract(const Simulation2DClient::MassData& value) noexcept {
    return {.mass = value.mass, .center = value.centerOfMass, .inertia = value.inertia};
}

// A material without a one-way direction crosses with a zero one, which no one-way material holds.
Simulation2DClient::Material ContractTypes2D::toContract(const PhysicsMaterial2D& value) noexcept {
    return {
        .density = value.density,
        .friction = value.friction,
        .restitution = value.restitution,
        .rollingResistance = value.rollingResistance,
        .tangentSpeed = value.tangentSpeed,
        .oneWay = value.oneWay.value_or(math::Vec2{}),
    };
}

PhysicsMaterial2D ContractTypes2D::fromContract(const Simulation2DClient::Material& value) noexcept {
    PhysicsMaterial2D material;
    material.density = value.density;
    material.friction = value.friction;
    material.restitution = value.restitution;
    material.rollingResistance = value.rollingResistance;
    material.tangentSpeed = value.tangentSpeed;
    if (value.oneWay != math::Vec2{}) {
        material.oneWay = value.oneWay;
    }

    return material;
}

Simulation2DClient::Filter ContractTypes2D::toContract(const CollisionFilter2D& value) noexcept {
    return {.category = value.category, .mask = value.mask, .group = value.group};
}

CollisionFilter2D ContractTypes2D::fromContract(const Simulation2DClient::Filter& value) noexcept {
    return {.category = value.category, .mask = value.mask, .group = value.group};
}

Simulation2DClient::Load ContractTypes2D::toContract(const Joint2D::Load& value) noexcept {
    return {.force = value.force, .torque = value.torque};
}

Joint2D::Load ContractTypes2D::fromContract(const Simulation2DClient::Load& value) noexcept {
    return {.force = value.force, .torque = value.torque};
}

Simulation2DClient::Spring ContractTypes2D::toContract(const Joint2D::Spring& value) noexcept {
    return {.frequency = value.frequency, .damping = value.damping};
}

Joint2D::Spring ContractTypes2D::fromContract(const Simulation2DClient::Spring& value) noexcept {
    return {.frequency = value.frequency, .damping = value.damping};
}

Simulation2DClient::Motor ContractTypes2D::toContract(const Joint2D::Motor& value) noexcept {
    return {
        .state = toEnum<Simulation2DClient::MotorState>(value.state),
        .targetVelocity = value.targetVelocity,
        .targetPosition = value.targetPosition,
        .maxForce = value.maxForce,
        .maxTorque = value.maxTorque,
        .spring = toContract(value.spring),
    };
}

Joint2D::Motor ContractTypes2D::fromContract(const Simulation2DClient::Motor& value) noexcept {
    return {
        .state = toEnum<Joint2D::MotorState>(value.state),
        .targetVelocity = value.targetVelocity,
        .targetPosition = value.targetPosition,
        .maxForce = value.maxForce,
        .maxTorque = value.maxTorque,
        .spring = fromContract(value.spring),
    };
}

Simulation2DClient::Break ContractTypes2D::toContract(const Simulation2D::Break& value) noexcept {
    return {.joint = value.joint, .first = value.first, .second = value.second.value_or(0), .load = toContract(value.load)};
}

Simulation2D::Break ContractTypes2D::fromContract(const Simulation2DClient::Break& value) noexcept {
    Simulation2D::Break broken{.joint = value.joint, .first = value.first, .load = fromContract(value.load)};
    if (value.second != 0) {
        broken.second = value.second;
    }

    return broken;
}

Simulation2DClient::Move ContractTypes2D::toContract(const Simulation2D::Move& value) noexcept {
    return {.body = value.body, .transform = toContract(value.transform)};
}

Simulation2D::Move ContractTypes2D::fromContract(const Simulation2DClient::Move& value) noexcept {
    return {.body = value.body, .transform = fromContract(value.transform)};
}

Simulation2DClient::Hit ContractTypes2D::toContract(const Simulation2D::Hit& value) noexcept {
    return {.found = true, .body = value.body, .hasChild = value.shape.has_value(), .child = value.shape.value_or(0), .point = value.point, .normal = value.normal, .distance = value.distance};
}

Simulation2D::Hit ContractTypes2D::fromContract(const Simulation2DClient::Hit& value) noexcept {
    return {.body = value.body, .shape = toChild(value.hasChild, value.child), .point = value.point, .normal = value.normal, .distance = value.distance};
}

Simulation2D::BodyId ContractTypes2D::fromContract(const Simulation2DClient::BodyEntry& value) noexcept {
    return value.body;
}

Simulation2D::JointId ContractTypes2D::fromContract(const Simulation2DClient::JointEntry& value) noexcept {
    return value.joint;
}

Simulation2DClient::Nearby ContractTypes2D::toContract(const Simulation2D::Nearby& value) noexcept {
    return {.body = value.body, .point = value.point, .category = value.category};
}

Simulation2D::Nearby ContractTypes2D::fromContract(const Simulation2DClient::Nearby& value) noexcept {
    return {.body = value.body, .point = value.point, .category = value.category};
}

Simulation2DClient::Ray ContractTypes2D::toContract(const math::Ray2D& value) noexcept {
    return {.origin = value.origin, .direction = value.direction, .length = value.length};
}

math::Ray2D ContractTypes2D::fromContract(const Simulation2DClient::Ray& value) noexcept {
    return {.origin = value.origin, .direction = value.direction, .length = value.length};
}

// The ids of bodies are the handles of the contract, so the ignored bodies cross as they are.
Simulation2DClient::QueryFilter ContractTypes2D::toContract(const Simulation2D::QueryFilter& value) noexcept {
    return {.mask = value.mask, .sensors = value.sensors, .ignored = value.ignored};
}

Simulation2D::QueryFilter ContractTypes2D::fromContract(const Simulation2DClient::QueryFilter& value) noexcept {
    return {.mask = value.mask, .sensors = value.sensors, .ignored = value.ignored};
}

Simulation2DClient::CharacterOptions ContractTypes2D::toContract(const Character2D::Options& value) noexcept {
    return {
        .position = value.position,
        .maxSlopeAngle = value.maxSlopeAngle,
        .stepHeight = value.stepHeight,
        .floorDistance = value.floorDistance,
        .strength = value.strength,
        .filter = toContract(value.filter),
    };
}

Character2D::Options ContractTypes2D::fromContract(const Simulation2DClient::CharacterOptions& value) noexcept {
    return {
        .position = value.position,
        .maxSlopeAngle = value.maxSlopeAngle,
        .stepHeight = value.stepHeight,
        .floorDistance = value.floorDistance,
        .strength = value.strength,
        .filter = fromContract(value.filter),
    };
}

ContactFilter2DClient::ContactMaterial ContractTypes2D::toContract(const ContactListener2D::Settings& value) noexcept {
    return {.friction = value.friction, .restitution = value.restitution};
}

ContactListener2D::Settings ContractTypes2D::fromContract(const ContactFilter2DClient::ContactMaterial& value) noexcept {
    return {.friction = value.friction, .restitution = value.restitution};
}

CharacterMotion2DClient::State ContractTypes2D::toContract(const CharacterMotion2D::State& value) noexcept {
    return {.position = value.position, .grounded = value.grounded, .onWall = value.onWall, .onCeiling = value.onCeiling};
}

CharacterMotion2D::State ContractTypes2D::fromContract(const CharacterMotion2DClient::State& value) noexcept {
    return {.position = value.position, .grounded = value.grounded, .onWall = value.onWall, .onCeiling = value.onCeiling};
}

CharacterMotion2DClient::Ground ContractTypes2D::toContract(const CharacterMotion2D::Ground& value) noexcept {
    return {.state = toEnum<CharacterMotion2DClient::GroundState>(value.state), .position = value.position, .normal = value.normal, .velocity = value.velocity, .body = value.body};
}

CharacterMotion2D::Ground ContractTypes2D::fromContract(const CharacterMotion2DClient::Ground& value) noexcept {
    return {.state = toEnum<CharacterGround2D::State>(value.state), .position = value.position, .normal = value.normal, .velocity = value.velocity, .body = value.body};
}

Simulation2DClient::BodyOptions ContractTypes2D::toContract(const Body2D::Options& value) noexcept {
    return {
        .type = toEnum<Simulation2DClient::BodyType>(value.type),
        .material = toContract(value.material),
        .filter = toContract(value.filter),
        .sensor = value.sensor,
        .events = toContract(value.events),
        .position = value.position,
        .rotation = value.rotation,
        .linearVelocity = value.linearVelocity,
        .angularVelocity = value.angularVelocity,
        .linearDamping = value.linearDamping,
        .angularDamping = value.angularDamping,
        .gravityScale = value.gravityScale,
        .locks = toContract(value.locks),
        .bullet = value.bullet,
        .continuousThreshold = value.continuousThreshold,
        .fastRotation = value.fastRotation,
        .sleepEnabled = value.sleepEnabled,
        .sleepVelocity = toSpeed(value.sleepVelocity),
        .next = value.next,
    };
}

Body2D::Options ContractTypes2D::fromContract(const Simulation2DClient::BodyOptions& value) noexcept {
    Body2D::Options options;
    options.type = toEnum<Body2D::Type>(value.type);
    options.material = fromContract(value.material);
    options.filter = fromContract(value.filter);
    options.sensor = value.sensor;
    options.events = fromContract(value.events);
    options.position = value.position;
    options.rotation = value.rotation;
    options.linearVelocity = value.linearVelocity;
    options.angularVelocity = value.angularVelocity;
    options.linearDamping = value.linearDamping;
    options.angularDamping = value.angularDamping;
    options.gravityScale = value.gravityScale;
    options.locks = fromContract(value.locks);
    options.bullet = value.bullet;
    options.continuousThreshold = value.continuousThreshold;
    options.fastRotation = value.fastRotation;
    options.sleepEnabled = value.sleepEnabled;
    options.sleepVelocity = fromSpeed(value.sleepVelocity);
    options.next = value.next;
    return options;
}

Simulation2DClient::BodyShape ContractTypes2D::toContract(const Simulation2D::BodyShape& value) noexcept {
    return {.material = toContract(value.material), .filter = toContract(value.filter), .sensor = value.sensor, .events = toContract(value.events)};
}

Simulation2D::BodyShape ContractTypes2D::fromContract(const Simulation2DClient::BodyShape& value) noexcept {
    return {.shape = nullptr, .material = fromContract(value.material), .filter = fromContract(value.filter), .sensor = value.sensor, .events = fromContract(value.events)};
}

// A joint without a limit or a break limit crosses with an infinite one, which the world never lets a joint hold.
Simulation2DClient::JointOptions ContractTypes2D::toContract(Joint2D::Type type, Simulation2D::BodyId first, std::optional<Simulation2D::BodyId> second, const Joint2D::Options& value) noexcept {
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    return {
        .type = toEnum<Simulation2DClient::JointType>(type),
        .first = first,
        .second = second.value_or(0),
        .point = value.point,
        .secondPoint = value.secondPoint.value_or(math::Vec2{}),
        .hasSecondPoint = value.secondPoint.has_value(),
        .axis = value.axis,
        .lower = value.lower.value_or(-kInfinity),
        .upper = value.upper.value_or(kInfinity),
        .motor = toContract(value.motor),
        .spring = toContract(value.spring),
        .friction = value.friction,
        .restLength = value.restLength,
        .collideConnected = value.collideConnected,
        .enabled = value.enabled,
        .breakForce = value.breakForce.value_or(kInfinity),
        .breakTorque = value.breakTorque.value_or(kInfinity),
    };
}

Joint2D::Options ContractTypes2D::fromContract(const Simulation2DClient::JointOptions& value) noexcept {
    constexpr float kInfinity = std::numeric_limits<float>::infinity();
    Joint2D::Options options;
    options.point = value.point;
    if (value.hasSecondPoint) {
        options.secondPoint = value.secondPoint;
    }

    options.axis = value.axis;
    if (value.lower != -kInfinity) {
        options.lower = value.lower;
    }
    if (value.upper != kInfinity) {
        options.upper = value.upper;
    }

    options.motor = fromContract(value.motor);
    options.spring = fromContract(value.spring);
    options.friction = value.friction;
    options.restLength = value.restLength;
    options.collideConnected = value.collideConnected;
    options.enabled = value.enabled;
    if (value.breakForce != kInfinity) {
        options.breakForce = value.breakForce;
    }
    if (value.breakTorque != kInfinity) {
        options.breakTorque = value.breakTorque;
    }

    return options;
}

ContactFilter2DClient::Contact ContractTypes2D::toContract(const Simulation2D::Contact& value, ContactPoints& points) noexcept {
    for (std::size_t index = 0; index < value.pointCount; ++index) {
        const ContactPoint2D& point = value.points[index];
        points[index] = ContactFilter2DClient::ContactPoint::toC({.point = point.point, .separation = point.separation, .normalImpulse = point.normalImpulse, .tangentImpulse = point.tangentImpulse});
    }

    return {
        .first = value.first,
        .second = value.second,
        .hasFirstChild = value.firstShape.has_value(),
        .firstChild = value.firstShape.value_or(0),
        .hasSecondChild = value.secondShape.has_value(),
        .secondChild = value.secondShape.value_or(0),
        .normal = value.normal,
        .speed = value.speed,
        .points = std::span(points.data(), value.pointCount),
    };
}

Simulation2D::Contact ContractTypes2D::fromContract(const ContactFilter2DClient::Contact& value) {
    if (value.points.size() > ContactEvent2D::kMaxPoints) {
        throw std::invalid_argument(std::format("A contact of a 2D physics backend holds {} points, and a contact holds at most {}.", value.points.size(), ContactEvent2D::kMaxPoints));
    }

    Simulation2D::Contact contact{
        .first = value.first,
        .second = value.second,
        .firstShape = toChild(value.hasFirstChild, value.firstChild),
        .secondShape = toChild(value.hasSecondChild, value.secondChild),
        .normal = value.normal,
        .speed = value.speed,
        .pointCount = value.points.size(),
    };
    for (std::size_t index = 0; index < value.points.size(); ++index) {
        const ContactFilter2DClient::ContactPoint point = ContactFilter2DClient::ContactPoint::fromC(value.points[index]);
        contact.points[index] = {.point = point.point, .separation = point.separation, .normalImpulse = point.normalImpulse, .tangentImpulse = point.tangentImpulse};
    }

    return contact;
}

Simulation2DClient::Part ContractTypes2D::toContract(const Simulation2D::Part& value, PartPoints& points, PartPoints& normals) noexcept {
    for (std::size_t index = 0; index < value.pointCount; ++index) {
        points[index] = core::ContractValues::toC(value.points[index]);
        normals[index] = core::ContractValues::toC(value.normals[index]);
    }

    return {
        .id = value.id,
        .body = value.body,
        .kind = toEnum<Simulation2DClient::PartKind>(value.kind),
        .points = std::span(points.data(), value.pointCount),
        .normals = std::span(normals.data(), value.pointCount),
        .radius = value.radius,
        .hasChild = value.shape.has_value(),
        .child = value.shape.value_or(0),
        .filter = toContract(value.filter),
        .sensor = value.sensor,
        .bounds = value.bounds,
    };
}

Simulation2D::Part ContractTypes2D::fromContract(const Simulation2DClient::Part& value) {
    if (value.points.size() > Simulation2D::kMaxPolygonPoints || value.normals.size() != value.points.size()) {
        throw std::invalid_argument(std::format("A part of a 2D physics backend holds {} points and {} normals, and a part holds one normal for each of at most {} points.", value.points.size(), value.normals.size(), Simulation2D::kMaxPolygonPoints));
    }

    Simulation2D::Part part{
        .id = value.id,
        .body = value.body,
        .kind = toEnum<Simulation2D::Part::Kind>(value.kind),
        .pointCount = value.points.size(),
        .radius = value.radius,
        .shape = toChild(value.hasChild, value.child),
        .filter = fromContract(value.filter),
        .sensor = value.sensor,
        .bounds = value.bounds,
    };
    for (std::size_t index = 0; index < value.points.size(); ++index) {
        part.points[index] = core::ContractValues::fromC(value.points[index]);
        part.normals[index] = core::ContractValues::fromC(value.normals[index]);
    }

    return part;
}

Simulation2DClient::Outline ContractTypes2D::toContract(const Body2D::Outline& value, std::vector<HaylenVec2>& points) {
    points.clear();
    for (const math::Vec2 point : value.points) {
        points.push_back(core::ContractValues::toC(point));
    }

    return {.points = points, .closed = value.closed};
}

Body2D::Outline ContractTypes2D::fromContract(const Simulation2DClient::Outline& value) {
    Body2D::Outline outline{.closed = value.closed};
    outline.points.reserve(value.points.size());
    for (const HaylenVec2 point : value.points) {
        outline.points.push_back(core::ContractValues::fromC(point));
    }

    return outline;
}

void ContractTypes2D::appendBytes(void* user, const void* item) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const StatePiece2D piece = core::ContractStruct::read<StatePiece2D>(item);
        auto& bytes = *static_cast<std::vector<std::byte>*>(user);
        bytes.insert(bytes.end(), piece.data.begin(), piece.data.end());
    });
    // clang-format on
}

std::optional<std::uint32_t> ContractTypes2D::toChild(bool has, std::uint32_t value) noexcept {
    return has ? std::optional(value) : std::nullopt;
}

// A speed that the backend chooses crosses as a negative one, which no set speed of the world is.
float ContractTypes2D::toSpeed(std::optional<float> value) noexcept {
    return value.value_or(-1.0F);
}

std::optional<float> ContractTypes2D::fromSpeed(float value) noexcept {
    if (value < 0.0F) {
        return std::nullopt;
    }

    return value;
}

} // namespace haylen::physics2d
