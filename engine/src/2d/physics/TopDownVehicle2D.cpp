#include "haylen/2d/physics/TopDownVehicle2D.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>

#include "2d/physics/ValueValidator2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics2d {

void TopDownVehicle2D::describe(core::TypeBuilder<TopDownVehicle2D>& type) {
    const core::TypeDescriptor::Flags shown{.inspect = true};
    const core::TypeDescriptor::Flags driven{.serialize = true, .animate = true, .inspect = true};
    type.name("TopDownVehicle2D");
    type.validity<&TopDownVehicle2D::isValid>();
    type.property<&TopDownVehicle2D::getForward, &TopDownVehicle2D::setForward>("forward", {.flags = driven});
    type.property<&TopDownVehicle2D::getRight, &TopDownVehicle2D::setRight>("right", {.flags = driven});
    type.property<&TopDownVehicle2D::getBrake, &TopDownVehicle2D::setBrake>("brake", {.flags = driven});
    type.property<&TopDownVehicle2D::isHandBrake, &TopDownVehicle2D::setHandBrake>("handBrake", {.flags = {.serialize = true, .inspect = true}});
    type.property<&TopDownVehicle2D::getSteeringAngle>("steeringAngle", {.flags = shown, .unit = "radians"});
    type.property<&TopDownVehicle2D::getSpeed>("speed", {.flags = shown, .unit = "units per second"});
    type.property<&TopDownVehicle2D::getSlip>("slip", {.flags = shown, .unit = "units per second"});
    type.property<&TopDownVehicle2D::isDrifting>("drifting", {.flags = shown});
}

TopDownVehicle2D::TopDownVehicle2D(PhysicsWorld2D& owner, const Options& settings) : world(owner), options(settings) {
    const bool sized = options.size.x > 0.0F && options.size.y > 0.0F && options.frontAxle > options.rearAxle;
    const bool driven = options.acceleration > 0.0F && options.reverseAcceleration > 0.0F && options.topSpeed > 0.0F && options.reverseSpeed > 0.0F && options.brakeAcceleration > 0.0F && options.grip > 0.0F;
    const bool shares = options.handBrakeGrip >= 0.0F && options.handBrakeGrip <= 1.0F && options.highSpeedLock >= 0.0F && options.highSpeedLock <= 1.0F;
    if (!sized || !driven || !shares || !(options.maxSteerAngle >= 0.0F) || !(options.steeringSpeed > 0.0F) || !(options.rollingDrag >= 0.0F)) {
        throw std::invalid_argument("A top-down vehicle needs a size, a front axle ahead of the rear one, positive accelerations, speeds, brake, grip and steering speed, a steering lock and rolling drag of zero or more, and a hand brake grip and high speed lock from 0 to 1.");
    }

    body = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{.size = options.size}), .material = {.density = options.density, .friction = options.friction, .restitution = options.restitution}, .filter = options.filter, .position = options.position, .rotation = options.rotation, .angularDamping = options.angularDamping, .bullet = options.bullet});
    hook = world.addStepHook(PhysicsWorld2D::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
    ending = world.addDestroyHook([this] { destroy(); });
    world.addHelper(*this);
    world.topDownVehicles.push_back(this);
}

TopDownVehicle2D::~TopDownVehicle2D() {
    destroy();
}

void TopDownVehicle2D::setForward(float value) {
    forward = ValueValidator2D::clampControl(value, -1.0F);
    if (forward != 0.0F && body.isValid()) {
        body.setAwake(true);
    }
}

void TopDownVehicle2D::setRight(float value) {
    right = ValueValidator2D::clampControl(value, -1.0F);
}

void TopDownVehicle2D::setBrake(float value) {
    brake = ValueValidator2D::clampControl(value, 0.0F);
}

float TopDownVehicle2D::getSpeed() const {
    return math::Vec2::dot(body.getLinearVelocity(), math::Vec2::fromAngle(body.getRotation()));
}

float TopDownVehicle2D::getSlip() const {
    const float rotation = body.getRotation();
    const math::Vec2 rear = body.getPosition() + math::Vec2::fromAngle(rotation, options.rearAxle);
    return math::Vec2::dot(body.getVelocityAt(rear), math::Vec2::fromAngle(rotation).getPerpendicular());
}

bool TopDownVehicle2D::updateAxle(float distance, float angle, float grip, bool driven, float deltaSeconds) {
    const float rotation = body.getRotation();
    const math::Vec2 heading = math::Vec2::fromAngle(rotation + angle);
    const math::Vec2 side = heading.getPerpendicular();
    const math::Vec2 point = body.getPosition() + math::Vec2::fromAngle(rotation, distance);
    const math::Vec2 velocity = body.getVelocityAt(point);
    const float mass = body.getMass() * 0.5F;

    // The tire cancels its sideways speed up to its grip and slides past it.
    const float lateral = -math::Vec2::dot(velocity, side) * mass;
    const float hold = grip * mass * deltaSeconds;
    body.applyImpulse(side * std::clamp(lateral, -hold, hold), point);
    const bool slid = std::abs(lateral) > hold;

    // Each driven axle pushes its share of the whole car.
    const float speed = math::Vec2::dot(velocity, heading);
    const float pushed = body.getMass() * (options.drive == Vehicle2D::Drive::All ? 0.5F : 1.0F);
    if (driven && forward > 0.0F && speed < options.topSpeed) {
        body.applyForce(heading * (forward * options.acceleration * pushed), point);
    } else if (driven && forward < 0.0F && speed > -options.reverseSpeed) {
        body.applyForce(heading * (forward * options.reverseAcceleration * pushed), point);
    }

    if (brake > 0.0F && speed != 0.0F) {
        const float stop = std::min(brake * options.brakeAcceleration * deltaSeconds, std::abs(speed)) * mass;
        body.applyImpulse(heading * std::copysign(stop, -speed), point);
    }

    return slid;
}

void TopDownVehicle2D::update(float deltaSeconds) {
    if (!body.isValid()) {
        return;
    }

    // The steering lock shrinks with speed, so the car stays drivable when it is fast.
    const float speed = getSpeed();
    const float fast = std::clamp(std::abs(speed) / options.topSpeed, 0.0F, 1.0F);
    const float target = right * options.maxSteerAngle * (1.0F + (options.highSpeedLock - 1.0F) * fast);
    const float turn = options.steeringSpeed * deltaSeconds;
    steeringAngle += std::clamp(target - steeringAngle, -turn, turn);

    // The front tires of a parked car still turn while it sleeps, and the impulses of its axles would only wake it.
    if (forward == 0.0F && !body.isAwake()) {
        drifting = false;
        return;
    }

    const bool frontDriven = options.drive != Vehicle2D::Drive::Rear;
    const bool rearDriven = options.drive != Vehicle2D::Drive::Front;
    const bool frontSlid = updateAxle(options.frontAxle, steeringAngle, options.grip, frontDriven, deltaSeconds);
    const bool rearSlid = updateAxle(options.rearAxle, 0.0F, options.grip * (handBrake ? options.handBrakeGrip : 1.0F), rearDriven, deltaSeconds);
    drifting = frontSlid || rearSlid;

    const math::Vec2 heading = math::Vec2::fromAngle(body.getRotation());
    const float drag = std::min(1.0F, options.rollingDrag * deltaSeconds);
    body.applyImpulse(heading * (-math::Vec2::dot(body.getLinearVelocity(), heading) * body.getMass() * drag));
}

void TopDownVehicle2D::destroy() {
    if (lifetime.isEnded()) {
        return;
    }

    // Ending the lifetime may let go of the last share of the vehicle, which stays until the call ends.
    const std::shared_ptr<TopDownVehicle2D> held = weak_from_this().lock();
    std::erase(world.topDownVehicles, this);
    world.removeHelper(*this);
    ending.disconnect();
    hook.disconnect();
    body.destroy();
    lifetime.end();
}

void TopDownVehicle2D::saveState(std::vector<std::byte>& bytes) const {
    for (const float value : {forward, right, brake, steeringAngle}) {
        physics::StateBytes::write(bytes, value);
    }

    physics::StateBytes::write(bytes, handBrake);
    physics::StateBytes::write(bytes, drifting);
}

bool TopDownVehicle2D::restoreState(std::span<const std::byte>& bytes) {
    const bool controls = physics::StateBytes::read(bytes, forward) && physics::StateBytes::read(bytes, right) && physics::StateBytes::read(bytes, brake) && physics::StateBytes::read(bytes, steeringAngle);
    return controls && physics::StateBytes::read(bytes, handBrake) && physics::StateBytes::read(bytes, drifting);
}

void TopDownVehicle2D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
}

void TopDownVehicle2D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {forward, right, brake, steeringAngle});
    hash.mix((handBrake ? 1U : 0U) | (drifting ? 2U : 0U));
}

} // namespace haylen::physics2d
