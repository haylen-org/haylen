#include "haylen/2d/physics/World2D.hpp"

#include <box2d/box2d.h>

#include <algorithm>
#include <bit>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/physics/BodyParts2D.hpp"
#include "2d/physics/Box2DConverter.hpp"
#include "2d/physics/PhysicsDebugDraw2D.hpp"
#include "2d/physics/StepTasks2D.hpp"
#include "2d/physics/WorldQueries2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/port/Contract.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::physics2d {

const WorldSettings2D World2D::kDefaultSettings{};
const float World2D::kRevoluteLimit = 0.99F * math::Math::kPi;
debug::ObjectCounter& World2D::bodyCounter = *new debug::ObjectCounter("PhysicsBody2D", debug::ObjectCounter::Kind::Native);
debug::ObjectCounter& World2D::contactCounter = *new debug::ObjectCounter("PhysicsContact2D", debug::ObjectCounter::Kind::Native);

// Decides in the pre-solve callback of Box2D whether a contact holds, first against the one-way platforms and then against the contact listeners of the world, which also change the friction and restitution of the contact, and in its pre-continuous callback whether a fast body stops on what it hits. They may run on several threads at once, so they only read the platforms, the dropping bodies, the standing contacts and the listeners, which change between steps, and the bodies, which stay still while Box2D collides.
class World2D::ContactFilter final {
  public:
    // The manifold normal points from the first shape to the second, and a contact that does not hold loses its points.
    static void preSolve(b2ShapeId shapeA, b2ShapeId shapeB, b2Manifold* manifold, b2ContactMaterial* material, void* context) {
        // clang-format off
        platform::BoundaryGuard::run(__func__, [&] {
            auto& world = *static_cast<World2D*>(context);
            const math::Vec2 normal{manifold->normal.x, manifold->normal.y};
            const Touch touch = deepest(shapeA, *manifold);
            if (!holds(world, shapeA, shapeB, normal, touch) || !holds(world, shapeB, shapeA, -normal, touch)) {
                manifold->pointCount = 0;
                return;
            }

            if (!world.listeners.empty() && !listen(world, shapeA, shapeB, *manifold, *material)) {
                manifold->pointCount = 0;
            }
        });
        // clang-format on
    }

    // A fast body reaches the surface it hits, so it stands on a platform it falls on from the open side, and passes a body that a listener refuses.
    static bool preContinuous(b2ShapeId shapeA, b2ShapeId shapeB, b2Pos point, b2Vec2 normal, void* context) {
        // clang-format off
        return platform::BoundaryGuard::run(__func__, true, [&]() -> bool {
            auto& world = *static_cast<World2D*>(context);
            const Touch touch{.point = point, .separation = 0.0F};
            if (!holds(world, shapeA, shapeB, {normal.x, normal.y}, touch) || !holds(world, shapeB, shapeA, {-normal.x, -normal.y}, touch)) {
                return false;
            }

            return world.listeners.empty() || validate(world, shapeA, shapeB);
        });
        // clang-format on
    }

    // Lists the shapes that touch a one-way platform after a step, which only those the platform held do, sorted for the lookups of the next step.
    void collectStanding(const World2D& world) {
        standing.clear();
        bodies.clear();
        for (const auto& [shape, platform] : world.oneWayShapes) {
            const std::uint64_t body = b2StoreBodyId(b2Shape_GetBody(b2LoadShapeId(shape)));
            if (std::find(bodies.begin(), bodies.end(), body) == bodies.end()) {
                bodies.push_back(body);
            }
        }

        for (const std::uint64_t body : bodies) {
            const b2BodyId id = b2LoadBodyId(body);
            contacts.resize(static_cast<std::size_t>(b2Body_GetContactCapacity(id)));
            const int count = b2Body_GetContactData(id, contacts.data(), static_cast<int>(contacts.size()));
            for (int index = 0; index < count; ++index) {
                const std::uint64_t first = b2StoreShapeId(contacts[static_cast<std::size_t>(index)].shapeIdA);
                const std::uint64_t second = b2StoreShapeId(contacts[static_cast<std::size_t>(index)].shapeIdB);
                if (world.oneWayShapes.contains(first)) {
                    standing.emplace_back(first, second);
                }

                if (world.oneWayShapes.contains(second)) {
                    standing.emplace_back(second, first);
                }
            }
        }

        std::sort(standing.begin(), standing.end());
        standing.erase(std::unique(standing.begin(), standing.end()), standing.end());
    }

  private:
    // Whether every listener lets the bodies of the shapes touch.
    [[nodiscard]] static bool validate(World2D& world, b2ShapeId shapeA, b2ShapeId shapeB) {
        const Body2D first{&world, b2StoreBodyId(b2Shape_GetBody(shapeA))};
        const Body2D second{&world, b2StoreBodyId(b2Shape_GetBody(shapeB))};
        return std::ranges::all_of(world.listeners, [&](ContactListener2D* listener) { return listener->validate(first, second); });
    }

    // Asks the listeners whether a contact holds and lets them change its material, with its points in world units measured from the origin of the first body, as Box2D keeps them before it solves the contact, and the speed at which the bodies close in at its deepest point.
    [[nodiscard]] static bool listen(World2D& world, b2ShapeId shapeA, b2ShapeId shapeB, const b2Manifold& manifold, b2ContactMaterial& material) {
        if (!validate(world, shapeA, shapeB)) {
            return false;
        }

        ContactEvent2D contact = Box2DConverter::toContact(&world, shapeA, shapeB);
        contact.normal = {manifold.normal.x, manifold.normal.y};
        contact.pointCount = static_cast<std::size_t>(std::clamp(manifold.pointCount, 0, static_cast<int>(ContactEvent2D::kMaxPoints)));
        const b2BodyId firstBody = b2Shape_GetBody(shapeA);
        const b2Vec2 origin = b2Body_GetPosition(firstBody);
        for (std::size_t index = 0; index < contact.pointCount; ++index) {
            const b2ManifoldPoint& source = manifold.points[index];
            contact.points[index] = {.point = Box2DConverter::toPixels(b2Add(origin, source.anchorA), world.pixelsPerMeter), .separation = source.separation * world.pixelsPerMeter};
        }

        const Touch touch = deepest(shapeA, manifold);
        const b2Vec2 relative = b2Sub(b2Body_GetWorldPointVelocity(b2Shape_GetBody(shapeB), touch.point), b2Body_GetWorldPointVelocity(firstBody, touch.point));
        contact.speed = std::max(0.0F, -(relative.x * manifold.normal.x + relative.y * manifold.normal.y)) * world.pixelsPerMeter;

        ContactListener2D::Settings settings{.friction = material.friction, .restitution = material.restitution};
        for (ContactListener2D* listener : world.listeners) {
            listener->adjust(contact, settings);
        }

        material.friction = settings.friction;
        material.restitution = settings.restitution;
        return true;
    }

    // The deepest point of a contact in world space and how far the shapes overlap there, negative while they do.
    struct Touch {
        b2Vec2 point{};
        float separation = 0.0F;
    };

    // Box2D measures the points of a manifold it has not solved yet from the origin of the body of the first shape.
    [[nodiscard]] static Touch deepest(b2ShapeId shapeA, const b2Manifold& manifold) {
        Touch touch{.point = manifold.points[0].anchorA, .separation = 0.0F};
        for (int index = 0; index < manifold.pointCount; ++index) {
            if (manifold.points[index].separation < touch.separation) {
                touch = {.point = manifold.points[index].anchorA, .separation = manifold.points[index].separation};
            }
        }

        touch.point = b2Add(b2Body_GetPosition(b2Shape_GetBody(shapeA)), touch.point);
        return touch;
    }

    // Returns whether a contact whose normal points from the platform to the other shape holds. It holds when the normal leans toward the open side of the platform and the other shape stood on the platform in the last step or was outside it at the start of this one, which the separation and the speed between them tell.
    static bool holds(const World2D& world, b2ShapeId platform, b2ShapeId other, math::Vec2 normal, const Touch& touch) {
        const auto found = world.oneWayShapes.find(b2StoreShapeId(platform));
        if (found == world.oneWayShapes.end()) {
            return true;
        }

        const b2BodyId otherBody = b2Shape_GetBody(other);
        if (world.droppingBodies.contains(b2StoreBodyId(otherBody)) || math::Vec2::dot(normal, found->second.worldDirection) < kOneWayThreshold) {
            return false;
        }

        if (std::binary_search(world.contactFilter->standing.begin(), world.contactFilter->standing.end(), std::pair{b2StoreShapeId(platform), b2StoreShapeId(other)})) {
            return true;
        }

        if (touch.separation >= -kOneWayDepth) {
            return true;
        }

        const b2Vec2 relative = b2Sub(b2Body_GetWorldPointVelocity(otherBody, touch.point), b2Body_GetWorldPointVelocity(b2Shape_GetBody(platform), touch.point));
        const float approach = -(relative.x * normal.x + relative.y * normal.y);
        return touch.separation + approach * world.lastStep >= -kOneWayDepth;
    }

    std::vector<std::pair<std::uint64_t, std::uint64_t>> standing;
    std::vector<std::uint64_t> bodies;
    std::vector<b2ContactData> contacts;
};

World2D::World2D(const WorldSettings2D& settings, core::JobSystem* jobSystem) : pixelsPerMeter(settings.pixelsPerMeter), subSteps(settings.subSteps), threads(settings.threads), interpolate(settings.interpolate), jobs(jobSystem), queries(std::make_unique<WorldQueries2D>(*this)), contactFilter(std::make_unique<ContactFilter>()) {
    if (settings.pixelsPerMeter <= 0.0F || settings.subSteps < 1 || settings.subSteps > kMaxSubSteps || settings.threads < 1) {
        throw std::invalid_argument("A physics world needs positive pixels per meter, from 1 to " + std::to_string(kMaxSubSteps) + " sub-steps and at least one thread.");
    }

    if (settings.threads > 1 && jobSystem == nullptr) {
        throw std::invalid_argument("A physics world with more than one thread needs a job system.");
    }

    b2WorldDef def = b2DefaultWorldDef();
    def.gravity = Box2DConverter::toMeters(settings.gravity, pixelsPerMeter);
    def.enableContinuous = settings.continuous;
    def.enableSleep = settings.sleepEnabled;
    def.contactHertz = settings.contactHertz;
    def.contactDampingRatio = settings.contactDampingRatio;
    if (settings.contactPushSpeed) {
        def.contactSpeed = *settings.contactPushSpeed / pixelsPerMeter;
    }

    if (settings.maxSpeed) {
        def.maximumLinearSpeed = *settings.maxSpeed / pixelsPerMeter;
    }

    if (settings.restitutionThreshold) {
        def.restitutionThreshold = *settings.restitutionThreshold / pixelsPerMeter;
    }

    if (settings.hitThreshold) {
        def.hitEventThreshold = *settings.hitThreshold / pixelsPerMeter;
    }

    contactHertz = def.contactHertz;
    contactDampingRatio = def.contactDampingRatio;
    contactPushSpeed = def.contactSpeed * pixelsPerMeter;

    // A platform without threads besides the one of the frames, such as a page, steps every world on that thread.
    if (!port::Contract::hasThreads()) {
        threads = 1;
    }

    // Box2D steps a world without task callbacks on threads of its own, so a world of one thread gives none and Box2D steps it on the calling thread.
    if (threads > 1) {
        threads = std::min(threads, kMaxThreads);
        tasks = std::make_unique<StepTasks2D>(*jobSystem);
        def.workerCount = threads;
        def.enqueueTask = &StepTasks2D::enqueue;
        def.finishTask = &StepTasks2D::finish;
        def.userTaskContext = tasks.get();
    }

    const b2WorldId world = b2CreateWorld(&def);
    if (!b2World_IsValid(world)) {
        throw std::runtime_error("Too many physics worlds exist at once to create another one.");
    }

    handle = b2StoreWorldId(world);
    b2World_SetPreSolveCallback(world, &ContactFilter::preSolve, &ContactFilter::preContinuous, this);
}

World2D::~World2D() {
    destroy();
}

void World2D::destroy() {
    if (isDestroyed()) {
        return;
    }

    b2DestroyWorld(b2LoadWorldId(handle));
    handle = 0;

    for (const std::shared_ptr<Hook>& hook : hooks) {
        hook->removed = true;
    }

    hooks.clear();
    events = {};
    jointBreaks.clear();
    destroyedBodies.clear();
    mouseJoints.clear();
    chainTies.clear();
    motions.clear();
    oneWayShapes.clear();
    listeners.clear();
    droppingBodies.clear();
    fastBodies.clear();
    bodyShapes.clear();
    liveBodies.set(0);
    liveContacts.set(0);
}

std::uint32_t World2D::getHandle() const {
    checkLive();
    return handle;
}

void World2D::checkLive() const {
    if (isDestroyed()) {
        throw std::logic_error("The physics world was destroyed.");
    }
}

Body2D World2D::addBody(const Body2D::Options& options) {
    options.material.validate();
    if (options.sensor && options.shape && options.shape->getKind() == CollisionShape2D::Kind::Chain) {
        throw std::invalid_argument("A physics chain cannot be a sensor.");
    }

    b2BodyDef def = b2DefaultBodyDef();
    def.type = Box2DConverter::toBodyType(options.type);
    def.position = Box2DConverter::toMeters(options.position, pixelsPerMeter);
    def.rotation = b2MakeRot(options.rotation);
    def.linearVelocity = Box2DConverter::toMeters(options.velocity, pixelsPerMeter);
    def.angularVelocity = options.angularVelocity;
    def.linearDamping = Box2DConverter::toDamping(options.linearDamping);
    def.angularDamping = Box2DConverter::toDamping(options.angularDamping);
    def.gravityScale = options.gravityScale;
    def.motionLocks = {.linearX = options.locks.x, .linearY = options.locks.y, .angularZ = options.locks.rotation};
    def.isBullet = options.bullet;
    def.safetyFactor = Box2DConverter::toContinuousThreshold(options.continuousThreshold);
    def.allowFastRotation = options.fastRotation;
    def.enableSleep = options.sleepEnabled;
    if (options.sleepThreshold) {
        def.sleepThreshold = Box2DConverter::toSpeed(*options.sleepThreshold, pixelsPerMeter);
    }

    Body2D body{this, b2StoreBodyId(b2CreateBody(b2LoadWorldId(getHandle()), &def))};
    bodyShapes[body.getId()] = {.shape = nullptr, .material = options.material, .filter = options.filter, .sensor = options.sensor, .events = options.events};
    if (options.fastRotation) {
        fastBodies.insert(body.getId());
    }

    // A shape that the world cannot build at its scale leaves no body behind.
    try {
        body.setShape(options.shape);
    } catch (...) {
        body.destroy();
        throw;
    }

    countObjects();
    return body;
}

void World2D::countObjects() {
    const b2Counters counters = b2World_GetCounters(b2LoadWorldId(getHandle()));
    liveBodies.set(static_cast<std::size_t>(counters.bodyCount));
    liveContacts.set(static_cast<std::size_t>(counters.contactCount));
}

Joint2D World2D::addJoint(Joint2D::Type type, Body2D first, Body2D second, const Joint2D::Options& options) {
    if (!first.isValid() || !second.isValid() || first.getWorld() != this || second.getWorld() != this) {
        throw std::invalid_argument("A joint needs two bodies of this world.");
    }

    checkLimits(type, options);

    const b2WorldId world = b2LoadWorldId(getHandle());
    const b2BodyId a = b2LoadBodyId(first.getId());
    const b2BodyId b = b2LoadBodyId(second.getId());
    const b2Vec2 anchorA = Box2DConverter::toMeters(options.anchorA, pixelsPerMeter);
    const b2Vec2 anchorB = Box2DConverter::toMeters(options.anchorB, pixelsPerMeter);
    const float maxForce = options.maxMotorForce / pixelsPerMeter;
    const float maxTorque = options.maxMotorTorque / (pixelsPerMeter * pixelsPerMeter);

    // Both frames sit on the anchor, turned along the axis in the world, so every joint measures its angle from the pose the bodies have now, and the x axis of the first frame is the slide axis of prismatic and wheel joints.
    const math::Vec2 direction = type == Joint2D::Type::Prismatic || type == Joint2D::Type::Wheel ? options.axis.getNormalized() : math::Vec2{1.0F, 0.0F};
    const b2Vec2 axis = b2Body_GetLocalVector(a, {direction.x, direction.y});
    b2JointDef base = b2DefaultFilterJointDef().base;
    base.bodyIdA = a;
    base.bodyIdB = b;
    base.localFrameA = {.p = b2Body_GetLocalPoint(a, anchorA), .q = {.c = axis.x, .s = axis.y}};
    base.localFrameB = {.p = b2Body_GetLocalPoint(b, anchorA), .q = b2InvMulRot(b2Body_GetRotation(b), b2MulRot(b2Body_GetRotation(a), base.localFrameA.q))};
    base.forceThreshold = options.breakForce ? *options.breakForce / pixelsPerMeter : FLT_MAX;
    base.torqueThreshold = options.breakTorque ? *options.breakTorque / (pixelsPerMeter * pixelsPerMeter) : FLT_MAX;
    base.collideConnected = options.collideConnected;
    b2JointId joint{};

    switch (type) {
    case Joint2D::Type::Distance: {
        const float length = options.length > 0.0F ? options.length / pixelsPerMeter : b2Distance(anchorA, anchorB);
        if (!(length >= Box2DConverter::kLinearSlop)) {
            throw std::invalid_argument("A distance joint needs a length of at least 0.005 meters.");
        }

        b2DistanceJointDef def = b2DefaultDistanceJointDef();
        def.base = base;
        def.base.localFrameB.p = b2Body_GetLocalPoint(b, anchorB);
        def.length = length;
        def.enableSpring = options.enableSpring;
        def.hertz = options.hertz;
        def.dampingRatio = options.dampingRatio;
        def.enableLimit = options.enableLimit;
        def.minLength = std::max(options.lower / pixelsPerMeter, Box2DConverter::kLinearSlop);
        def.maxLength = std::max(options.upper / pixelsPerMeter, def.minLength);
        def.enableMotor = options.enableMotor;
        def.motorSpeed = options.motorSpeed / pixelsPerMeter;
        def.maxMotorForce = maxForce;
        joint = b2CreateDistanceJoint(world, &def);
        break;
    }
    case Joint2D::Type::Revolute: {
        b2RevoluteJointDef def = b2DefaultRevoluteJointDef();
        def.base = base;
        def.enableLimit = options.enableLimit;
        def.lowerAngle = options.lower;
        def.upperAngle = options.upper;
        def.enableMotor = options.enableMotor;
        def.motorSpeed = options.motorSpeed;
        def.maxMotorTorque = maxTorque;
        def.enableSpring = options.enableSpring;
        def.hertz = options.hertz;
        def.dampingRatio = options.dampingRatio;
        def.targetAngle = options.targetAngle;
        joint = b2CreateRevoluteJoint(world, &def);
        break;
    }
    case Joint2D::Type::Prismatic: {
        b2PrismaticJointDef def = b2DefaultPrismaticJointDef();
        def.base = base;
        def.enableLimit = options.enableLimit;
        def.lowerTranslation = options.lower / pixelsPerMeter;
        def.upperTranslation = options.upper / pixelsPerMeter;
        def.enableMotor = options.enableMotor;
        def.motorSpeed = options.motorSpeed / pixelsPerMeter;
        def.maxMotorForce = maxForce;
        def.enableSpring = options.enableSpring;
        def.hertz = options.hertz;
        def.dampingRatio = options.dampingRatio;
        def.targetTranslation = options.targetTranslation / pixelsPerMeter;
        joint = b2CreatePrismaticJoint(world, &def);
        break;
    }
    case Joint2D::Type::Weld: {
        b2WeldJointDef def = b2DefaultWeldJointDef();
        def.base = base;
        def.linearHertz = options.hertz;
        def.angularHertz = options.hertz;
        def.linearDampingRatio = options.dampingRatio;
        def.angularDampingRatio = options.dampingRatio;
        joint = b2CreateWeldJoint(world, &def);
        break;
    }
    case Joint2D::Type::Wheel: {
        b2WheelJointDef def = b2DefaultWheelJointDef();
        def.base = base;
        def.enableSpring = options.enableSpring;
        def.hertz = options.hertz;
        def.dampingRatio = options.dampingRatio;
        def.enableLimit = options.enableLimit;
        def.lowerTranslation = options.lower / pixelsPerMeter;
        def.upperTranslation = options.upper / pixelsPerMeter;
        def.enableMotor = options.enableMotor;
        def.motorSpeed = options.motorSpeed;
        def.maxMotorTorque = maxTorque;
        joint = b2CreateWheelJoint(world, &def);
        break;
    }
    case Joint2D::Type::Mouse: {
        // A mouse joint is a motor joint whose spring pulls the grabbed point of the second body toward a target held by the first, and whose turning friction keeps the body from spinning around the point.
        b2MotorJointDef def = b2DefaultMotorJointDef();
        def.base = base;
        def.base.localFrameA = {.p = b2Body_GetLocalPoint(a, anchorB), .q = b2Rot_identity};
        def.base.localFrameB = {.p = b2Body_GetLocalPoint(b, anchorB), .q = b2Rot_identity};
        def.linearHertz = options.hertz > 0.0F ? options.hertz : kMouseHertz;
        def.linearDampingRatio = options.dampingRatio > 0.0F ? options.dampingRatio : kMouseDampingRatio;
        def.maxSpringForce = maxForce > 0.0F ? maxForce : kMouseAcceleration * b2Body_GetMass(b);
        def.maxVelocityTorque = getMouseTurnFriction(second.getId(), def.maxSpringForce);
        joint = b2CreateMotorJoint(world, &def);
        mouseJoints.insert(b2StoreJointId(joint));
        break;
    }
    case Joint2D::Type::Motor: {
        // The spring of a motor joint pulls the origin of the second body toward the offset it has now in the space of the first.
        b2MotorJointDef def = b2DefaultMotorJointDef();
        def.base = base;
        def.base.localFrameA = {.p = b2Body_GetLocalPoint(a, b2Body_GetPosition(b)), .q = b2InvMulRot(b2Body_GetRotation(a), b2Body_GetRotation(b))};
        def.base.localFrameB = b2Transform_identity;
        def.linearHertz = options.hertz > 0.0F ? options.hertz : kMotorHertz;
        def.angularHertz = def.linearHertz;
        def.linearDampingRatio = options.dampingRatio > 0.0F ? options.dampingRatio : kMotorDampingRatio;
        def.angularDampingRatio = def.linearDampingRatio;
        def.maxSpringForce = maxForce;
        def.maxSpringTorque = maxTorque;
        joint = b2CreateMotorJoint(world, &def);
        break;
    }
    case Joint2D::Type::Filter: {
        b2FilterJointDef def = b2DefaultFilterJointDef();
        def.base.bodyIdA = a;
        def.base.bodyIdB = b;
        joint = b2CreateFilterJoint(world, &def);
        break;
    }
    }

    return {this, b2StoreJointId(joint)};
}

// Returns the most torque, in Box2D units, with which a mouse joint keeps its body from spinning around the grabbed point: a share of its pull at the radius of gyration of the body, the distance at which the mass of the body turns as it does.
float World2D::getMouseTurnFriction(std::uint64_t body, float force) {
    const b2MassData mass = b2Body_GetMassData(b2LoadBodyId(body));
    return mass.mass > 0.0F ? kMouseTurnFriction * std::sqrt(mass.rotationalInertia / mass.mass) * force : 0.0F;
}

// Box2D rejects limits it cannot hold even while they are disabled.
void World2D::checkLimits(Joint2D::Type type, const Joint2D::Options& options) {
    const bool ordered = options.lower <= options.upper;
    if (type == Joint2D::Type::Revolute && (!ordered || options.lower < -kRevoluteLimit || options.upper > kRevoluteLimit)) {
        throw std::invalid_argument("A revolute joint needs a lower limit that is not above the upper one, both within 0.99 pi radians of zero.");
    }

    if ((type == Joint2D::Type::Prismatic || type == Joint2D::Type::Wheel || type == Joint2D::Type::Distance) && !ordered) {
        throw std::invalid_argument("A prismatic, wheel or distance joint needs a lower limit that is not above the upper one.");
    }

    if ((type == Joint2D::Type::Prismatic || type == Joint2D::Type::Wheel) && options.axis.isZero()) {
        throw std::invalid_argument("A prismatic or wheel joint needs an axis that is not zero.");
    }

    if ((options.breakForce && !(*options.breakForce >= 0.0F)) || (options.breakTorque && !(*options.breakTorque >= 0.0F))) {
        throw std::invalid_argument("A joint needs a break force and a break torque of zero or more.");
    }
}

void World2D::addContactListener(ContactListener2D& listener) {
    checkLive();
    if (std::ranges::find(listeners, &listener) != listeners.end()) {
        return;
    }

    listeners.push_back(&listener);
    if (listeners.size() == 1) {
        updatePreSolve();
    }
}

void World2D::removeContactListener(ContactListener2D& listener) {
    if (std::erase(listeners, &listener) > 0 && listeners.empty() && !isDestroyed()) {
        updatePreSolve();
    }
}

// Box2D asks for the callback only for the contacts of parts that turned it on, so a part that needs it neither for a platform nor for a listener costs the step nothing.
void World2D::updatePreSolve() {
    for (const auto& [body, record] : bodyShapes) {
        for (const b2ShapeId part : BodyParts2D::read(body)) {
            b2Shape_EnablePreSolveEvents(part, needsPreSolve(oneWayShapes.contains(b2StoreShapeId(part))));
        }
    }
}

std::uint64_t World2D::addStepHook(StepPhase phase, StepHook hook) {
    checkLive();
    const std::uint64_t id = nextHook++;
    hooks.push_back(std::make_shared<Hook>(Hook{.id = id, .phase = phase, .function = std::move(hook)}));
    return id;
}

void World2D::removeStepHook(std::uint64_t id) {
    const auto found = std::ranges::find_if(hooks, [id](const std::shared_ptr<Hook>& hook) { return hook->id == id; });
    if (found == hooks.end()) {
        return;
    }

    (*found)->removed = true;
    hooks.erase(found);
}

void World2D::tieToChain(const Joint2D& joint, std::span<const Joint2D> chain) {
    ChainTie& tie = chainTies.emplace_back();
    tie.joint = joint.getId();
    for (const Joint2D& link : chain) {
        tie.chain.push_back(link.getId());
    }
}

// Destroys the joints whose chains lost a link since the last step, so the pieces of a cut rope fall apart.
void World2D::releaseBrokenChains() {
    // clang-format off
    std::erase_if(chainTies, [](const ChainTie& tie) {
        const b2JointId joint = b2LoadJointId(tie.joint);
        if (!b2Joint_IsValid(joint)) {
            return true;
        }

        if (std::all_of(tie.chain.begin(), tie.chain.end(), [](std::uint64_t link) { return b2Joint_IsValid(b2LoadJointId(link)); })) {
            return false;
        }

        b2DestroyJoint(joint);
        return true;
    });
    // clang-format on
}

// A hook may add, remove or run hooks, so the phase runs a snapshot of them, holding each one while it runs.
void World2D::runHooks(StepPhase phase, float deltaSeconds) {
    const std::size_t base = runningHooks.size();
    const RunningScope scope(runningHooks, base);
    runningHooks.insert(runningHooks.end(), hooks.begin(), hooks.end());
    const std::size_t end = runningHooks.size();

    for (std::size_t index = base; index < end; ++index) {
        const std::shared_ptr<Hook> hook = runningHooks[index];
        if (!hook->removed && hook->phase == phase) {
            hook->function(deltaSeconds);
        }
    }
}

// Turns the direction of every one-way platform with its body before the step, so the pre-solve callback reads it without touching Box2D, lists the shapes that stand on the platforms and counts down the bodies that drop through platforms.
void World2D::prepareOneWayPlatforms(float deltaSeconds) {
    for (auto platform = oneWayShapes.begin(); platform != oneWayShapes.end();) {
        const b2ShapeId shape = b2LoadShapeId(platform->first);
        if (!b2Shape_IsValid(shape)) {
            platform = oneWayShapes.erase(platform);
            continue;
        }

        const b2Vec2 direction = b2RotateVector(b2Body_GetRotation(b2Shape_GetBody(shape)), {platform->second.direction.x, platform->second.direction.y});
        platform->second.worldDirection = {direction.x, direction.y};
        ++platform;
    }

    contactFilter->collectStanding(*this);
    std::erase_if(droppingBodies, [](const auto& body) { return body.second <= 0.0F || !b2Body_IsValid(b2LoadBodyId(body.first)); });

    for (auto& [id, seconds] : droppingBodies) {
        seconds -= deltaSeconds;
    }
}

bool World2D::isDroppingThrough(const Body2D& body) const {
    return droppingBodies.contains(body.getId());
}

void World2D::step(float deltaSeconds) {
    const b2WorldId world = b2LoadWorldId(getHandle());
    releaseBrokenChains();
    const auto hooksStart = std::chrono::steady_clock::now();
    runHooks(StepPhase::Before, deltaSeconds);
    auto hookTime = std::chrono::steady_clock::now() - hooksStart;

    // A hook that destroyed the world ends the step.
    if (isDestroyed()) {
        return;
    }

    prepareOneWayPlatforms(deltaSeconds);
    lastStep = deltaSeconds;

    if (tasks) {
        tasks->setParallel(b2World_GetAwakeBodyCount(world) >= kParallelBodies);
    }

    b2World_Step(world, deltaSeconds, subSteps);

    events.contactsRead = false;
    events.sensorsRead = false;
    jointBreaks.clear();
    breakJoints();

    if (interpolate) {
        recordMotion();
    }

    countObjects();

    const auto afterStart = std::chrono::steady_clock::now();
    runHooks(StepPhase::After, deltaSeconds);
    hookTime += std::chrono::steady_clock::now() - afterStart;
    hookMilliseconds = std::chrono::duration<float, std::milli>(hookTime).count();
}

// Destroys the joints whose force or torque passed their break limits in a sub-step of this step, which Box2D reports in the order of their ids, and forgets the mouse joints that are gone.
void World2D::breakJoints() {
    const b2JointEvents loaded = b2World_GetJointEvents(b2LoadWorldId(getHandle()));
    for (int index = 0; index < loaded.count; ++index) {
        const b2JointId joint = loaded.jointEvents[index].jointId;
        if (!b2Joint_IsValid(joint)) {
            continue;
        }

        jointBreaks.push_back({
            .joint = {this, b2StoreJointId(joint)},
            .first = {this, b2StoreBodyId(b2Joint_GetBodyA(joint))},
            .second = {this, b2StoreBodyId(b2Joint_GetBodyB(joint))},
            .force = Box2DConverter::toPixels(b2Joint_GetConstraintForce(joint), pixelsPerMeter),
            .torque = b2Joint_GetConstraintTorque(joint) * pixelsPerMeter * pixelsPerMeter,
        });
        b2DestroyJoint(joint);
    }

    std::erase_if(mouseJoints, [](std::uint64_t joint) { return !b2Joint_IsValid(b2LoadJointId(joint)); });
}

// Keeps the transforms of the last two steps of every body that moved, indexed by the slot of the body.
void World2D::recordMotion() {
    ++motionStep;
    const b2BodyEvents moves = b2World_GetBodyEvents(b2LoadWorldId(getHandle()));
    for (int index = 0; index < moves.moveCount; ++index) {
        const b2BodyMoveEvent& move = moves.moveEvents[index];
        const auto slot = static_cast<std::size_t>(move.bodyId.index1 - 1);
        if (slot >= motions.size()) {
            motions.resize(slot + 1);
        }

        Motion& motion = motions[slot];
        const std::uint64_t id = b2StoreBodyId(move.bodyId);
        const Transform current{Box2DConverter::toPixels(move.transform.p, pixelsPerMeter), b2Rot_GetAngle(move.transform.q)};
        motion.previous = motion.id == id ? motion.current : current;
        motion.current = current;
        motion.id = id;
        motion.step = motionStep;
    }
}

World2D::Transform World2D::blendMotion(const Body2D& body, float blend) const {
    const b2Transform transform = b2Body_GetTransform(b2LoadBodyId(body.getId()));
    const Transform actual{Box2DConverter::toPixels(transform.p, pixelsPerMeter), b2Rot_GetAngle(transform.q)};
    const auto slot = static_cast<std::size_t>(b2LoadBodyId(body.getId()).index1 - 1);
    if (slot >= motions.size()) {
        return actual;
    }

    const Motion& motion = motions[slot];
    if (motion.id != body.getId() || motion.step != motionStep || motion.current.position != actual.position || motion.current.rotation != actual.rotation) {
        return actual;
    }

    const float turn = std::remainder(motion.current.rotation - motion.previous.rotation, math::Math::kTau);
    return {math::Vec2::lerp(motion.previous.position, motion.current.position, blend), motion.previous.rotation + turn * blend};
}

World2D::Transform World2D::getInterpolatedTransform(const Body2D& body, float blend) const {
    if (!interpolate) {
        throw std::logic_error("Only a world created with interpolation blends the transforms of its bodies.");
    }

    if (body.getWorld() != this || !body.isValid()) {
        throw std::invalid_argument("Body transforms need live bodies of this world.");
    }

    return blendMotion(body, std::clamp(blend, 0.0F, 1.0F));
}

void World2D::readContactEvents() const {
    if (events.contactsRead) {
        return;
    }

    events.contactsRead = true;
    events.contactBegins.clear();
    events.contactEnds.clear();
    events.contactHits.clear();

    auto* self = const_cast<World2D*>(this);
    const b2ContactEvents contacts = b2World_GetContactEvents(b2LoadWorldId(getHandle()));
    for (int index = 0; index < contacts.beginCount; ++index) {
        const b2ContactBeginTouchEvent& event = contacts.beginEvents[index];
        events.contactBegins.push_back(Box2DConverter::toSolvedContact(self, event.shapeIdA, event.shapeIdB, event.contactId, pixelsPerMeter));
    }

    for (int index = 0; index < contacts.endCount; ++index) {
        const b2ContactEndTouchEvent& event = contacts.endEvents[index];
        events.contactEnds.push_back(Box2DConverter::toContact(self, event.shapeIdA, event.shapeIdB));
    }

    // A hit whose contact ended within the step keeps the point and normal Box2D recorded for it.
    for (int index = 0; index < contacts.hitCount; ++index) {
        const b2ContactHitEvent& event = contacts.hitEvents[index];
        ContactEvent2D hit = Box2DConverter::toSolvedContact(self, event.shapeIdA, event.shapeIdB, event.contactId, pixelsPerMeter);
        if (hit.pointCount == 0) {
            hit.pointCount = 1;
            hit.points[0].point = Box2DConverter::toPixels(event.point, pixelsPerMeter);
            hit.normal = {event.normal.x, event.normal.y};
        }

        hit.speed = event.approachSpeed * pixelsPerMeter;
        events.contactHits.push_back(hit);
    }
}

void World2D::readSensorEvents() const {
    if (events.sensorsRead) {
        return;
    }

    events.sensorsRead = true;
    events.sensorBegins.clear();
    events.sensorEnds.clear();

    auto* self = const_cast<World2D*>(this);
    const b2SensorEvents sensors = b2World_GetSensorEvents(b2LoadWorldId(getHandle()));
    for (int index = 0; index < sensors.beginCount; ++index) {
        events.sensorBegins.push_back(Box2DConverter::toSensorEvent(self, sensors.beginEvents[index].sensorShapeId, sensors.beginEvents[index].visitorShapeId));
    }

    for (int index = 0; index < sensors.endCount; ++index) {
        events.sensorEnds.push_back(Box2DConverter::toSensorEvent(self, sensors.endEvents[index].sensorShapeId, sensors.endEvents[index].visitorShapeId));
    }
}

const std::vector<ContactEvent2D>& World2D::getContactBegins() const {
    readContactEvents();
    return events.contactBegins;
}

const std::vector<ContactEvent2D>& World2D::getContactEnds() const {
    readContactEvents();
    return events.contactEnds;
}

const std::vector<ContactEvent2D>& World2D::getContactHits() const {
    readContactEvents();
    return events.contactHits;
}

const std::vector<SensorEvent2D>& World2D::getSensorBegins() const {
    readSensorEvents();
    return events.sensorBegins;
}

const std::vector<SensorEvent2D>& World2D::getSensorEnds() const {
    readSensorEvents();
    return events.sensorEnds;
}

void World2D::takeDestroyedBodies(std::vector<std::uint64_t>& ids) {
    ids.insert(ids.end(), destroyedBodies.begin(), destroyedBodies.end());
    destroyedBodies.clear();
}

void World2D::forgetBody(std::uint64_t id) {
    destroyedBodies.push_back(id);
    droppingBodies.erase(id);
    fastBodies.erase(id);
    bodyShapes.erase(id);
}

void World2D::checkTransforms(std::span<const Body2D> bodies, std::size_t valueCount) const {
    if (valueCount < bodies.size() * 3) {
        throw std::invalid_argument("Body transforms take three floats for each body.");
    }

    for (const Body2D& body : bodies) {
        if (body.getWorld() != this || !body.isValid()) {
            throw std::invalid_argument("Body transforms need live bodies of this world.");
        }
    }
}

void World2D::readTransforms(std::span<const Body2D> bodies, std::span<float> values, std::optional<float> blend) const {
    checkTransforms(bodies, values.size());

    if (blend && !interpolate) {
        throw std::logic_error("Only a world created with interpolation blends the transforms of its bodies.");
    }

    for (std::size_t index = 0; index < bodies.size(); ++index) {
        Transform transform;
        if (blend) {
            transform = blendMotion(bodies[index], std::clamp(*blend, 0.0F, 1.0F));
        } else {
            const b2Transform current = b2Body_GetTransform(b2LoadBodyId(bodies[index].getId()));
            transform = {Box2DConverter::toPixels(current.p, pixelsPerMeter), b2Rot_GetAngle(current.q)};
        }

        values[index * 3] = transform.position.x;
        values[index * 3 + 1] = transform.position.y;
        values[index * 3 + 2] = transform.rotation;
    }
}

void World2D::writeTransforms(std::span<const Body2D> bodies, std::span<const float> values) {
    checkTransforms(bodies, values.size());

    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const b2Vec2 position = Box2DConverter::toMeters({values[index * 3], values[index * 3 + 1]}, pixelsPerMeter);
        b2Body_SetTransform(b2LoadBodyId(bodies[index].getId()), position, b2MakeRot(values[index * 3 + 2]));
    }
}

void World2D::setGravity(math::Vec2 value) {
    b2World_SetGravity(b2LoadWorldId(getHandle()), Box2DConverter::toMeters(value, pixelsPerMeter));
    wakeAll();
}

math::Vec2 World2D::getGravity() const {
    return Box2DConverter::toPixels(b2World_GetGravity(b2LoadWorldId(getHandle())), pixelsPerMeter);
}

// Box2D wakes every sleeping island when sleeping turns off.
void World2D::wakeAll() {
    const b2WorldId world = b2LoadWorldId(getHandle());
    if (b2World_IsSleepingEnabled(world)) {
        b2World_EnableSleeping(world, false);
        b2World_EnableSleeping(world, true);
    }
}

void World2D::setSubSteps(int value) {
    if (value < 1 || value > kMaxSubSteps) {
        throw std::invalid_argument("A physics world takes from 1 to " + std::to_string(kMaxSubSteps) + " sub-steps.");
    }

    subSteps = value;
}

void World2D::setContinuousEnabled(bool value) {
    b2World_EnableContinuous(b2LoadWorldId(getHandle()), value);
}

bool World2D::isContinuousEnabled() const {
    return b2World_IsContinuousEnabled(b2LoadWorldId(getHandle()));
}

void World2D::setSleepEnabled(bool value) {
    b2World_EnableSleeping(b2LoadWorldId(getHandle()), value);
}

bool World2D::isSleepEnabled() const {
    return b2World_IsSleepingEnabled(b2LoadWorldId(getHandle()));
}

void World2D::setMaxSpeed(float value) {
    b2World_SetMaxLinearSpeed(b2LoadWorldId(getHandle()), Box2DConverter::toSpeed(value, pixelsPerMeter));
}

float World2D::getMaxSpeed() const {
    return b2World_GetMaxLinearSpeed(b2LoadWorldId(getHandle())) * pixelsPerMeter;
}

void World2D::applyContactTuning() {
    b2World_SetContactTuning(b2LoadWorldId(getHandle()), contactHertz, contactDampingRatio, contactPushSpeed / pixelsPerMeter);
}

void World2D::setContactHertz(float value) {
    contactHertz = Box2DConverter::toPositive(value, "A physics world needs a positive contact stiffness.");
    applyContactTuning();
}

void World2D::setContactDampingRatio(float value) {
    contactDampingRatio = Box2DConverter::toPositive(value, "A physics world needs a positive contact damping ratio.");
    applyContactTuning();
}

void World2D::setContactPushSpeed(float value) {
    contactPushSpeed = Box2DConverter::toSpeed(value, pixelsPerMeter) * pixelsPerMeter;
    applyContactTuning();
}

void World2D::setRestitutionThreshold(float value) {
    b2World_SetRestitutionThreshold(b2LoadWorldId(getHandle()), Box2DConverter::toSpeed(value, pixelsPerMeter));
}

float World2D::getRestitutionThreshold() const {
    return b2World_GetRestitutionThreshold(b2LoadWorldId(getHandle())) * pixelsPerMeter;
}

void World2D::setHitThreshold(float value) {
    b2World_SetHitEventThreshold(b2LoadWorldId(getHandle()), Box2DConverter::toSpeed(value, pixelsPerMeter));
}

float World2D::getHitThreshold() const {
    return b2World_GetHitEventThreshold(b2LoadWorldId(getHandle())) * pixelsPerMeter;
}

std::optional<RaycastHit2D> World2D::raycast(const math::Ray2D& ray, const QueryFilter2D& filter) {
    checkLive();
    return queries->castRay(ray, WorldQueries2D::Collect::Closest, filter, nullptr);
}

std::optional<RaycastHit2D> World2D::raycastAny(const math::Ray2D& ray, const QueryFilter2D& filter) {
    checkLive();
    return queries->castRay(ray, WorldQueries2D::Collect::Any, filter, nullptr);
}

void World2D::raycastAll(const math::Ray2D& ray, std::vector<RaycastHit2D>& hits, const QueryFilter2D& filter) {
    checkLive();
    static_cast<void>(queries->castRay(ray, WorldQueries2D::Collect::All, filter, &hits));
}

std::optional<RaycastHit2D> World2D::castShape(const CollisionShape2D& shape, const Transform& start, math::Vec2 motion, const QueryFilter2D& filter) {
    checkLive();
    return queries->castShape(shape, start, motion, WorldQueries2D::Collect::Closest, filter, nullptr);
}

std::optional<RaycastHit2D> World2D::castShapeAny(const CollisionShape2D& shape, const Transform& start, math::Vec2 motion, const QueryFilter2D& filter) {
    checkLive();
    return queries->castShape(shape, start, motion, WorldQueries2D::Collect::Any, filter, nullptr);
}

void World2D::castShapeAll(const CollisionShape2D& shape, const Transform& start, math::Vec2 motion, std::vector<RaycastHit2D>& hits, const QueryFilter2D& filter) {
    checkLive();
    static_cast<void>(queries->castShape(shape, start, motion, WorldQueries2D::Collect::All, filter, &hits));
}

void World2D::overlapShape(const CollisionShape2D& shape, const Transform& transform, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->overlapShape(shape, transform, bodies, filter);
}

void World2D::queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->queryPoint(point, bodies, filter);
}

void World2D::queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->queryCircle(circle, bodies, filter);
}

void World2D::queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->queryRect(rect, bodies, filter);
}

void World2D::pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    checkLive();
    queries->pick(point, radius, bodies, filter);
}

void World2D::raycastBatch(RayBatch2D& batch, const QueryFilter2D& filter) {
    checkLive();
    queries->raycastBatch(batch, filter);
}

std::uint64_t World2D::computeStateHash(std::span<const Body2D> bodies) const {
    core::Fnv1a<std::uint64_t> hash;
    for (const Body2D& body : bodies) {
        if (body.getWorld() != this || !body.isValid()) {
            throw std::invalid_argument("A state hash needs live bodies of this world.");
        }

        const b2BodyId id = b2LoadBodyId(body.getId());
        const b2Transform transform = b2Body_GetTransform(id);
        const b2Vec2 velocity = b2Body_GetLinearVelocity(id);

        for (const float value : {transform.p.x, transform.p.y, transform.q.c, transform.q.s, velocity.x, velocity.y, b2Body_GetAngularVelocity(id)}) {
            hash.mix(std::bit_cast<std::uint32_t>(value));
        }
    }

    return hash.getValue();
}

void World2D::debugDraw(const debug::DebugDrawClient& target) const {
    PhysicsDebugDraw2D(target, pixelsPerMeter).draw(b2LoadWorldId(getHandle()));
}

std::size_t World2D::getBodyCount() const {
    return static_cast<std::size_t>(b2World_GetCounters(b2LoadWorldId(getHandle())).bodyCount);
}

std::size_t World2D::getAwakeBodyCount() const {
    return static_cast<std::size_t>(b2World_GetAwakeBodyCount(b2LoadWorldId(getHandle())));
}

World2D::Stats World2D::getStats() const {
    const b2WorldId world = b2LoadWorldId(getHandle());
    const b2Counters counters = b2World_GetCounters(world);
    const b2Profile profile = b2World_GetProfile(world);
    return {
        .bodies = counters.bodyCount,
        .awakeBodies = b2World_GetAwakeBodyCount(world),
        .shapes = counters.shapeCount,
        .contacts = counters.contactCount,
        .joints = counters.jointCount,
        .islands = counters.islandCount,
        .stepMilliseconds = profile.step,
        .collideMilliseconds = profile.collide,
        .solveMilliseconds = profile.solve,
        .continuousMilliseconds = profile.bullets,
        .sleepMilliseconds = profile.sleepIslands,
        .hookMilliseconds = hookMilliseconds,
    };
}

} // namespace haylen::physics2d
