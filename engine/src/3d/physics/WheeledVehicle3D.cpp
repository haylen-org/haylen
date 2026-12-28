#include "haylen/3d/physics/WheeledVehicle3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/physics/VehicleHelper3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3D.hpp"
#include "haylen/math/AngleLimit.hpp"

namespace haylen::physics3d {

void WheeledVehicle3D::describe(core::TypeBuilder<WheeledVehicle3D>& type) {
    const core::TypeDescriptor::Flags shown{.inspect = true};
    type.name("WheeledVehicle3D");
    type.validity<&WheeledVehicle3D::isValid>();
    type.property<&WheeledVehicle3D::getSteering>("steering", {.flags = shown});
    type.property<&WheeledVehicle3D::getEngineRPM>("rpm", {.flags = shown, .unit = "revolutions per minute"});
    type.property<&WheeledVehicle3D::getGear, &WheeledVehicle3D::setGear>("gear", {.flags = {.serialize = true, .inspect = true}});
    type.property<&WheeledVehicle3D::getWheelCount>("wheelCount", {.flags = shown});
}

// The chassis is a body of the world that the vehicle owns, so the world counts it and the vehicle takes it out again.
WheeledVehicle3D::WheeledVehicle3D(PhysicsWorld3D& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    const Body3D::Options chassis = VehicleHelper3D::describeChassis(options);
    check(options);
    options.rotation = chassis.rotation;
    options.maxPitchRollAngle = math::AngleLimit::halfTurn().toExact(options.maxPitchRollAngle);
    for (Wheel& wheel : options.wheels) {
        wheel.maxSteerAngle = math::AngleLimit::quarterTurn().toExact(wheel.maxSteerAngle);
    }

    if (options.lean) {
        options.lean->maxAngle = math::AngleLimit::quarterTurn().toExact(options.lean->maxAngle);
    }

    body = world.addBody(chassis);
    try {
        motion = world.changeSimulation().createWheeledVehicle(body.getId(), options);
    } catch (...) {
        body.destroy();
        throw;
    }

    largestLock = std::ranges::max(options.wheels, {}, &Wheel::maxSteerAngle).maxSteerAngle;
    ending = world.addDestroyHook([this] { destroy(); });
    steering = world.addStepHook(PhysicsWorld3D::StepPhase::Before, [this](float deltaSeconds) { steer(deltaSeconds); });
    world.wheeledVehicles.push_back(this);
    world.addHelper(*this);
}

WheeledVehicle3D::~WheeledVehicle3D() {
    destroy();
}

// The motion lets go of the chassis before the chassis leaves the world.
void WheeledVehicle3D::destroy() noexcept {
    if (motion == nullptr) {
        return;
    }

    // Ending the lifetime may let go of the last share of the vehicle, which stays until the call ends.
    const std::shared_ptr<WheeledVehicle3D> held = weak_from_this().lock();
    std::erase(world.wheeledVehicles, this);
    world.removeHelper(*this);
    ending.disconnect();
    steering.disconnect();
    motion.reset();
    world.changeSimulation().destroyBody(body.getId());
    world.forgetBody(body.getId());
    lifetime.end();
}

void WheeledVehicle3D::check(const Options& value) const {
    for (const Wheel& wheel : value.wheels) {
        const std::array<float, 3> limits{wheel.maxSteerAngle, wheel.maxBrakeTorque, wheel.maxHandBrakeTorque};
        if (!VehicleHelper3D::isNonNegative(limits) || !math::AngleLimit::quarterTurn().holds(wheel.maxSteerAngle)) {
            throw std::invalid_argument("The \"maxBrakeTorque\" and \"maxHandBrakeTorque\" of the wheels of a 3D vehicle must be finite numbers of zero or more, and their \"maxSteerAngle\" an angle from 0 to a quarter turn, in radians.");
        }

        if (!wheel.steeringAxis.isFinite() || wheel.steeringAxis.isZero()) {
            throw std::invalid_argument("The \"steeringAxis\" of a wheel of a 3D vehicle must be a finite direction that is not zero.");
        }

        if (!isFrictionCurve(wheel.longitudinalFriction) || !isFrictionCurve(wheel.lateralFriction)) {
            throw std::invalid_argument("The \"longitudinalFriction\" and \"lateralFriction\" of a wheel of a 3D vehicle are curves of at least one point, each a slip and a friction of zero or more, whose slips grow from each point to the next.");
        }
    }

    const auto inRange = [&value](std::size_t index) { return index < value.wheels.size(); };
    const auto fits = [&inRange](const std::optional<std::size_t>& index) { return !index || inRange(*index); };
    const bool differentialsFit = std::ranges::all_of(value.differentials, [&](const Differential& each) { return (each.leftWheel || each.rightWheel) && fits(each.leftWheel) && fits(each.rightWheel) && each.leftWheel != each.rightWheel; });
    const bool barsFit = std::ranges::all_of(value.antiRollBars, [&](const AntiRollBar& each) { return inRange(each.leftWheel) && inRange(each.rightWheel) && each.leftWheel != each.rightWheel; });
    if (!differentialsFit || !barsFit) {
        throw std::invalid_argument("The differentials and anti-roll bars of a 3D vehicle name two different wheels, or a differential one wheel, by their places in the list of wheels.");
    }

    checkDifferentials(value);
    if (!std::ranges::all_of(value.antiRollBars, [](const AntiRollBar& each) { return std::isfinite(each.stiffness) && each.stiffness >= 0.0F; })) {
        throw std::invalid_argument("The anti-roll bars of a 3D vehicle need a \"stiffness\" of zero or more.");
    }

    const bool steers = std::isfinite(value.steeringSpeed) && value.steeringSpeed > 0.0F && std::isfinite(value.highSpeed) && value.highSpeed > 0.0F;
    if (!steers || !(value.highSpeedLock >= 0.0F && value.highSpeedLock <= 1.0F)) {
        throw std::invalid_argument("The \"steeringSpeed\" and \"highSpeed\" of a 3D vehicle must be finite numbers above zero, and its \"highSpeedLock\" a share from 0 to 1.");
    }

    if (!(value.tractionControl >= 0.0F && value.tractionControl <= 1.0F)) {
        throw std::invalid_argument("The \"tractionControl\" of a 3D vehicle must be a share from 0, off, to 1, whole.");
    }

    VehicleHelper3D::checkDrive(value.engine, value.gearbox);
    if (value.lean && value.wheels.size() != 2) {
        throw std::invalid_argument("A 3D motorcycle needs two wheels, the front wheel first.");
    }

    if (value.lean) {
        const std::array<float, 3> balance{value.lean->maxAngle, value.lean->springConstant, value.lean->springDamping};
        if (!VehicleHelper3D::isNonNegative(balance) || !math::AngleLimit::quarterTurn().holds(value.lean->maxAngle)) {
            throw std::invalid_argument("The \"lean\" of a 3D motorcycle needs a \"maxAngle\" from 0 to a quarter turn, in radians, and a \"springConstant\" and a \"springDamping\" of zero or more.");
        }
    }
}

// The differentials share the whole torque of the engine, so a vehicle drives at least one, and their shares add up to the engine.
void WheeledVehicle3D::checkDifferentials(const Options& value) {
    bool shaped = true;
    float shares = 0.0F;
    for (const Differential& each : value.differentials) {
        const bool ratio = std::isfinite(each.ratio) && each.ratio > 0.0F;
        const bool split = each.leftRightSplit >= 0.0F && each.leftRightSplit <= 1.0F;
        const bool slip = each.limitedSlipRatio > 1.0F;
        const bool share = std::isfinite(each.engineTorqueRatio) && each.engineTorqueRatio >= 0.0F;
        shaped = shaped && ratio && split && slip && share;
        shares += each.engineTorqueRatio;
    }

    if (value.differentials.empty() || !shaped || std::abs(shares - 1.0F) > kShareTolerance) {
        throw std::invalid_argument("A 3D vehicle needs at least one differential, each with a \"ratio\" above zero, a \"leftRightSplit\" from 0 to 1, a \"limitedSlipRatio\" above 1 and an \"engineTorqueRatio\" of zero or more, and the \"engineTorqueRatio\" values of its differentials, their shares of the engine, must add up to 1.");
    }

    if (!(value.differentialLimitedSlipRatio > 1.0F)) {
        throw std::invalid_argument("The \"differentialLimitedSlipRatio\" of a 3D vehicle must be a number above 1.");
    }
}

bool WheeledVehicle3D::isFrictionCurve(const std::vector<math::Vec2>& points) {
    const auto valid = [](math::Vec2 point) { return std::isfinite(point.x) && std::isfinite(point.y) && point.x >= 0.0F && point.y >= 0.0F; };
    const auto growing = [](math::Vec2 lhs, math::Vec2 rhs) { return lhs.x >= rhs.x; };
    return !points.empty() && std::ranges::all_of(points, valid) && std::ranges::adjacent_find(points, growing) == points.end();
}

void WheeledVehicle3D::requireLive() const {
    if (motion == nullptr) {
        throw std::logic_error("The 3D vehicle was destroyed.");
    }
}

WheeledVehicle3D::Input WheeledVehicle3D::getInput() const {
    requireLive();
    return input;
}

// A brake that lets go must reach a vehicle that fell asleep on a slope, while one that the app sets again in every frame must not keep a parked vehicle awake.
void WheeledVehicle3D::setInput(const Input& value) {
    requireLive();
    VehicleHelper3D::checkInput(value);
    const bool wakes = value != input || value.forward != 0.0F;
    input = value;
    motion->setInput({.forward = input.forward, .right = applied, .brake = input.brake, .handBrake = input.handBrake});
    if (wakes) {
        body.setAwake(true);
    }
}

// The wheels turn toward the steering of the input at the steering speed, within a lock that shrinks in a straight line from the whole lock at rest to the high speed lock at the high speed. The vehicle stays awake while the wheels are on their way, and once they arrive the lock follows the speed without waking it, so a vehicle at rest sleeps.
void WheeledVehicle3D::steer(float deltaSeconds) {
    const float speed = body.getLinearVelocity().getLength();
    const float fast = std::min(speed / options.highSpeed, 1.0F);
    const float lock = 1.0F + (options.highSpeedLock - 1.0F) * fast;
    const float target = input.right * lock;
    const float turn = largestLock > 0.0F ? options.steeringSpeed * deltaSeconds / largestLock : 1.0F;
    const float next = applied + std::clamp(target - applied, -turn, turn);
    if (next == applied) {
        return;
    }

    applied = next;
    motion->setInput({.forward = input.forward, .right = applied, .brake = input.brake, .handBrake = input.handBrake});
    if (applied != target) {
        body.setAwake(true);
    }
}

float WheeledVehicle3D::getSteering() const {
    requireLive();
    return applied;
}

float WheeledVehicle3D::getEngineRPM() const {
    requireLive();
    return motion->getEngineRPM();
}

int WheeledVehicle3D::getGear() const {
    requireLive();
    return motion->getGear();
}

void WheeledVehicle3D::setGear(int value) {
    requireLive();
    VehicleHelper3D::checkGear(options.gearbox, value);
    motion->setGear(value);
}

std::size_t WheeledVehicle3D::getWheelCount() const {
    requireLive();
    return options.wheels.size();
}

VehicleWheelState3D WheeledVehicle3D::getWheel(std::size_t index) const {
    requireLive();
    if (index >= options.wheels.size()) {
        throw std::out_of_range("The 3D vehicle has no wheel at that place.");
    }

    VehicleWheelState3D state = motion->getWheel(index);
    VehicleHelper3D::findGround(world, state);
    return state;
}

Body3D WheeledVehicle3D::getBody() const {
    requireLive();
    return body;
}

void WheeledVehicle3D::saveState(WorldState3D::Writer& state) const {
    state.write(input);
    state.write(applied);
}

// The motion takes its input back with the state of the simulation.
bool WheeledVehicle3D::restoreState(WorldState3D::Reader& state) {
    return state.read(input) && state.read(applied);
}

void WheeledVehicle3D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
    hash.mix(static_cast<std::uint64_t>(options.wheels.size()));
}

// The motion holds the input in the state of the simulation, which the hash of the simulation covers.
void WheeledVehicle3D::hashState(core::Fnv1a<std::uint64_t>&) const {}

} // namespace haylen::physics3d
