#include "haylen/3d/physics/TrackedVehicle3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <utility>

#include "3d/physics/VehicleHelper3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3D.hpp"
#include "haylen/math/AngleLimit.hpp"

namespace haylen::physics3d {

void TrackedVehicle3D::describe(core::TypeBuilder<TrackedVehicle3D>& type) {
    const core::TypeDescriptor::Flags shown{.inspect = true};
    type.name("TrackedVehicle3D");
    type.validity<&TrackedVehicle3D::isValid>();
    type.property<&TrackedVehicle3D::getEngineRPM>("rpm", {.flags = shown, .unit = "revolutions per minute"});
    type.property<&TrackedVehicle3D::getGear, &TrackedVehicle3D::setGear>("gear", {.flags = {.serialize = true, .inspect = true}});
    type.property<&TrackedVehicle3D::getWheelCount>("wheelCount", {.flags = shown});
}

// The chassis is a body of the world that the vehicle owns, so the world counts it and the vehicle takes it out again.
TrackedVehicle3D::TrackedVehicle3D(PhysicsWorld3D& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    const Body3D::Options chassis = VehicleHelper3D::describeChassis(options);
    check(options);
    options.rotation = chassis.rotation;
    options.maxPitchRollAngle = math::AngleLimit::halfTurn().toExact(options.maxPitchRollAngle);
    body = world.addBody(chassis);
    try {
        motion = world.changeSimulation().createTrackedVehicle(body.getId(), options);
    } catch (...) {
        body.destroy();
        throw;
    }

    ending = world.addDestroyHook([this] { destroy(); });
    world.trackedVehicles.push_back(this);
    world.addHelper(*this);
}

TrackedVehicle3D::~TrackedVehicle3D() {
    destroy();
}

// The motion lets go of the chassis before the chassis leaves the world.
void TrackedVehicle3D::destroy() noexcept {
    if (motion == nullptr) {
        return;
    }

    // Ending the lifetime may let go of the last share of the vehicle, which stays until the call ends.
    const std::shared_ptr<TrackedVehicle3D> held = weak_from_this().lock();
    std::erase(world.trackedVehicles, this);
    world.removeHelper(*this);
    ending.disconnect();
    motion.reset();
    world.changeSimulation().destroyBody(body.getId());
    world.forgetBody(body.getId());
    lifetime.end();
}

// The engine turns the driven wheel of each track and the track turns its other wheels, so every wheel needs exactly one track to roll with.
void TrackedVehicle3D::check(const Options& value) const {
    for (const Wheel& wheel : value.wheels) {
        const std::array<float, 2> friction{wheel.longitudinalFriction, wheel.lateralFriction};
        if (!VehicleHelper3D::isNonNegative(friction)) {
            throw std::invalid_argument("The \"longitudinalFriction\" and \"lateralFriction\" of the wheels of a 3D tracked vehicle must be finite numbers of zero or more.");
        }
    }

    std::vector<int> tracksOfWheels(value.wheels.size(), 0);
    for (const Track* track : {&value.leftTrack, &value.rightTrack}) {
        const bool inRange = std::ranges::all_of(track->wheels, [&value](std::size_t each) { return each < value.wheels.size(); });
        if (track->wheels.empty() || !inRange || std::ranges::find(track->wheels, track->drivenWheel) == track->wheels.end()) {
            throw std::invalid_argument("Each track of a 3D tracked vehicle needs its wheels, by their places in the list of wheels, with its \"drivenWheel\" among them.");
        }

        for (const std::size_t wheel : track->wheels) {
            ++tracksOfWheels[wheel];
        }

        const std::array<float, 2> limits{track->angularDamping, track->maxBrakeTorque};
        const bool turns = std::isfinite(track->inertia) && track->inertia > 0.0F && std::isfinite(track->differentialRatio) && track->differentialRatio > 0.0F;
        if (!turns || !VehicleHelper3D::isNonNegative(limits)) {
            throw std::invalid_argument("The tracks of a 3D tracked vehicle need an \"inertia\" and a \"differentialRatio\" above zero and an \"angularDamping\" and a \"maxBrakeTorque\" of zero or more.");
        }
    }

    if (std::ranges::any_of(tracksOfWheels, [](int count) { return count != 1; })) {
        throw std::invalid_argument("Every wheel of a 3D tracked vehicle belongs to exactly one of its tracks.");
    }

    VehicleHelper3D::checkDrive(value.engine, value.gearbox);
}

void TrackedVehicle3D::requireLive() const {
    if (motion == nullptr) {
        throw std::logic_error("The 3D vehicle was destroyed.");
    }
}

TrackedVehicle3D::Input TrackedVehicle3D::getInput() const {
    requireLive();
    return input;
}

// A ratio of zero would stop its track from taking any share of the engine, which leaves its speed undefined, so a stopped track is a brake instead. The ratios alone do not move a vehicle whose throttle is closed, so they never wake it.
void TrackedVehicle3D::setInput(const Input& value) {
    requireLive();
    VehicleHelper3D::checkInput(value);
    const bool wakes = value.forward != 0.0F || value.forward != input.forward || value.brake != input.brake;
    input = value;
    motion->setInput(input);
    if (wakes) {
        body.setAwake(true);
    }
}

float TrackedVehicle3D::getEngineRPM() const {
    requireLive();
    return motion->getEngineRPM();
}

int TrackedVehicle3D::getGear() const {
    requireLive();
    return motion->getGear();
}

void TrackedVehicle3D::setGear(int value) {
    requireLive();
    VehicleHelper3D::checkGear(options.gearbox, value);
    motion->setGear(value);
}

std::size_t TrackedVehicle3D::getWheelCount() const {
    requireLive();
    return options.wheels.size();
}

VehicleWheelState3D TrackedVehicle3D::getWheel(std::size_t index) const {
    requireLive();
    if (index >= options.wheels.size()) {
        throw std::out_of_range("The 3D vehicle has no wheel at that place.");
    }

    VehicleWheelState3D state = motion->getWheel(index);
    VehicleHelper3D::findGround(world, state);
    return state;
}

Body3D TrackedVehicle3D::getBody() const {
    requireLive();
    return body;
}

void TrackedVehicle3D::saveState(WorldState3D::Writer& state) const {
    state.write(input);
}

// The motion takes its input back with the state of the simulation.
bool TrackedVehicle3D::restoreState(WorldState3D::Reader& state) {
    return state.read(input);
}

void TrackedVehicle3D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
    hash.mix(static_cast<std::uint64_t>(options.wheels.size()));
}

// The motion holds the input in the state of the simulation, which the hash of the simulation covers.
void TrackedVehicle3D::hashState(core::Fnv1a<std::uint64_t>&) const {}

} // namespace haylen::physics3d
