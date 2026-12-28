#include "haylen/2d/physics/Vehicle2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>

#include "2d/physics/ValueValidator2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics2d {

void Vehicle2D::describe(core::TypeBuilder<Vehicle2D>& type) {
    const core::TypeDescriptor::Flags shown{.inspect = true};
    const core::TypeDescriptor::Flags driven{.serialize = true, .animate = true, .inspect = true};
    type.name("Vehicle2D");
    type.validity<&Vehicle2D::isValid>();
    type.property<&Vehicle2D::getForward, &Vehicle2D::setForward>("forward", {.flags = driven});
    type.property<&Vehicle2D::getBrake, &Vehicle2D::setBrake>("brake", {.flags = driven});
    type.property<&Vehicle2D::isOnGround>("onGround", {.flags = shown});
    type.property<&Vehicle2D::getSpeed>("speed", {.flags = shown, .unit = "units per second"});
}

Vehicle2D::Vehicle2D(PhysicsWorld2D& owner, const Options& settings) : world(owner), options(settings) {
    const bool sized = options.chassisSize.x > 0.0F && options.chassisSize.y > 0.0F && options.wheelRadius > 0.0F;
    const bool driven = options.acceleration > 0.0F && options.topSpeed > 0.0F && options.brakeAcceleration > 0.0F;
    if (!sized || !(options.suspensionTravel >= 0.0F) || options.filter.group >= 0 || !driven || !(options.antiRoll >= 0.0F && options.antiRoll <= 1.0F) || !(options.airControl >= 0.0F)) {
        throw std::invalid_argument("A vehicle needs a chassis and wheels with a size, a suspension travel of zero or more, a negative collision group, a positive acceleration, top speed and brake, air control of zero or more and an anti-roll from 0 to 1.");
    }

    world.requireCapability(world.getCapabilities().contacts, Simulation2DClient::kWithoutContacts);

    // A vehicle that fails halfway, such as on a bad material, leaves no bodies behind.
    try {
        build();
    } catch (...) {
        destroyBodies();
        throw;
    }

    hook = world.addStepHook(PhysicsWorld2D::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
    ending = world.addDestroyHook([this] { destroy(); });
    world.addHelper(*this);
    world.vehicles.push_back(this);
}

Vehicle2D::~Vehicle2D() {
    destroy();
}

void Vehicle2D::build() {
    body = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{.size = options.chassisSize}), .material = {.density = options.density}, .filter = options.filter, .position = options.position, .bullet = options.bullet});
    const std::shared_ptr<const CollisionShape2D> tire = CollisionShape2D::make(CollisionShape2D::Circle{.radius = options.wheelRadius});

    axles = {options.rearWheel, options.frontWheel};
    for (std::size_t index = 0; index < axles.size(); ++index) {
        const math::Vec2 center = options.position + axles[index];
        Body2D& wheel = wheels[index];
        wheel = world.addBody({.shape = tire, .material = {.density = options.wheelDensity, .friction = options.wheelFriction}, .filter = options.filter, .position = center, .bullet = options.bullet, .fastRotation = true});
        const Joint2D::Options joint{
            .point = center,
            .axis = {0.0F, 1.0F},
            .lower = -options.suspensionTravel,
            .upper = options.suspensionTravel,
            .motor = {.state = Joint2D::MotorState::Velocity, .maxTorque = 0.0F},
            .spring = {.frequency = options.suspensionFrequency, .damping = options.suspensionDamping},
        };
        suspension[index] = world.addJoint(Joint2D::Type::Wheel, body, wheel, joint);
    }

    // A low center of mass keeps the car on its wheels, so it sits at the height of the axles unless the options place it.
    const float axleHeight = (options.rearWheel.y + options.frontWheel.y) * 0.5F;
    body.setCenterOfMass(options.centerOfMass.value_or(math::Vec2{0.0F, axleHeight}));

    const float mass = body.getMass() + wheels[0].getMass() + wheels[1].getMass();
    const float drivenWheels = options.drive == Drive::All ? 2.0F : 1.0F;
    driveTorque = mass * options.acceleration * options.wheelRadius / drivenWheels;
    brakeTorque = mass * options.brakeAcceleration * options.wheelRadius * 0.5F;
    applyControls();
}

bool Vehicle2D::isDriven(std::size_t wheel) const noexcept {
    return options.drive == Drive::All || (options.drive == Drive::Rear) == (wheel == 0);
}

// A change of the motors wakes the car, so the same control again, which an app sets in every frame, leaves a parked car asleep.
void Vehicle2D::setForward(float value) {
    const float throttle = ValueValidator2D::clampControl(value, -1.0F);
    if (throttle == forward) {
        return;
    }

    forward = throttle;
    applyControls();
}

void Vehicle2D::setBrake(float value) {
    const float share = ValueValidator2D::clampControl(value, 0.0F);
    if (share == brake) {
        return;
    }

    brake = share;
    applyControls();
}

// The motors aim at the top speed with the torque the throttle asks for, so the car accelerates at most at its acceleration. Without throttle or brake the motors only hold back the wheels a little, so the car rolls on and slows down slowly.
void Vehicle2D::applyControls() {
    constexpr float kRollingDrag = 0.03F;
    const float wheelSpeed = options.topSpeed / options.wheelRadius;
    for (std::size_t index = 0; index < suspension.size(); ++index) {
        Joint2D& joint = suspension[index];
        if (brake > 0.0F) {
            joint.setMotor({.state = Joint2D::MotorState::Velocity, .maxTorque = brake * brakeTorque});
        } else if (forward != 0.0F && isDriven(index)) {
            joint.setMotor({.state = Joint2D::MotorState::Velocity, .targetVelocity = std::copysign(wheelSpeed, forward), .maxTorque = std::abs(forward) * driveTorque});
        } else {
            joint.setMotor({.state = Joint2D::MotorState::Velocity, .maxTorque = kRollingDrag * driveTorque});
        }
    }
}

bool Vehicle2D::isOnGround() const {
    const Simulation2D& simulation = world.getSimulation();
    return std::ranges::any_of(wheels, [&simulation](const Body2D& wheel) { return wheel.isValid() && simulation.isTouching(wheel.getId()); });
}

float Vehicle2D::getSpeed() const {
    return math::Vec2::dot(body.getLinearVelocity(), math::Vec2::fromAngle(body.getRotation()));
}

// The compression of a wheel is how far it rose along the suspension axis from where it started, in world units.
float Vehicle2D::getCompression(std::size_t wheel) const {
    const Simulation2D& simulation = world.getSimulation();
    const math::Vec2 anchor = simulation.toWorldPoint(body.getId(), axles[wheel]);
    const math::Vec2 axis = simulation.toWorldVector(body.getId(), {0.0F, 1.0F});
    return -math::Vec2::dot(wheels[wheel].getPosition() - anchor, axis);
}

// A parked car sleeps, and the forces of its springs would only wake it, while a throttle keeps a car that something holds awake.
void Vehicle2D::update(float) {
    if (!isValid() || (forward == 0.0F && !body.isAwake())) {
        return;
    }

    body.setAwake(true);

    if (!isOnGround()) {
        if (forward != 0.0F) {
            // The throttle lifts the nose in the air, which turns the chassis counter-clockwise on screen.
            body.applyTorque(-forward * options.airControl * body.getInertia(), true);
        }

        return;
    }

    if (options.antiRoll <= 0.0F) {
        return;
    }

    // The coupling pushes the more compressed axle up and the other one down, like a bar between the springs, which resists pitching and leaves bumps that lift both wheels alone.
    const float omega = math::Math::kTau * options.suspensionFrequency;
    const float stiffness = options.antiRoll * body.getMass() * 0.5F * omega * omega;
    const float force = stiffness * (getCompression(1) - getCompression(0));
    const Simulation2D& simulation = world.getSimulation();
    const math::Vec2 axis = simulation.toWorldVector(body.getId(), {0.0F, 1.0F});
    for (std::size_t index = 0; index < wheels.size(); ++index) {
        const float sign = index == 1 ? 1.0F : -1.0F;
        const math::Vec2 push = axis * (sign * force);
        const math::Vec2 anchor = simulation.toWorldPoint(body.getId(), axles[index]);
        body.applyForce(-push, anchor, true);
        wheels[index].applyForce(push, std::nullopt, true);
    }
}

bool Vehicle2D::isValid() const noexcept {
    return body.isValid() && wheels[0].isValid() && wheels[1].isValid();
}

void Vehicle2D::destroy() {
    if (lifetime.isEnded()) {
        return;
    }

    // Ending the lifetime may let go of the last share of the vehicle, which stays until the call ends.
    const std::shared_ptr<Vehicle2D> held = weak_from_this().lock();
    std::erase(world.vehicles, this);
    world.removeHelper(*this);
    ending.disconnect();
    hook.disconnect();
    destroyBodies();
    lifetime.end();
}

void Vehicle2D::destroyBodies() {
    body.destroy();

    for (Body2D& wheel : wheels) {
        wheel.destroy();
    }
}

void Vehicle2D::saveState(std::vector<std::byte>& bytes) const {
    for (const float value : {forward, brake, driveTorque, brakeTorque}) {
        physics::StateBytes::write(bytes, value);
    }
}

// The motors of the wheels belong to the joints, which the simulation restores.
bool Vehicle2D::restoreState(std::span<const std::byte>& bytes) {
    return physics::StateBytes::read(bytes, forward) && physics::StateBytes::read(bytes, brake) && physics::StateBytes::read(bytes, driveTorque) && physics::StateBytes::read(bytes, brakeTorque);
}

void Vehicle2D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
}

void Vehicle2D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {forward, brake, driveTorque, brakeTorque});
}

} // namespace haylen::physics2d
