#include "haylen/3d/physics/TrackedVehicle3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/physics/VehicleHelper3D.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3D.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

// The chassis is a body of the world that the vehicle owns, so the world counts it and the vehicle takes it out again.
TrackedVehicle3D::TrackedVehicle3D(World& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    const Body::Options chassis = VehicleHelper3D::describeChassis(options);
    check(options);
    options.rotation = chassis.rotation;
    body = world.addBody(chassis);
    motion = world.changeSimulation().createTrackedVehicle(body.getId(), options);
    ending = world.addDestroyHook([this] { destroy(); });
}

TrackedVehicle3D::~TrackedVehicle3D() {
    destroy();
}

// The motion lets go of the chassis before the chassis leaves the world.
void TrackedVehicle3D::destroy() noexcept {
    if (motion == nullptr) {
        return;
    }

    world.removeDestroyHook(ending);
    ending = 0;
    motion.reset();
    world.changeSimulation().destroyBody(body.getId());
    world.forgetBody(body.getId());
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

// A ratio of zero would stop its track from taking any share of the engine, which leaves its speed undefined, so a stopped track is a brake instead.
void TrackedVehicle3D::setInput(const Input& value) {
    requireLive();
    const auto within = [](float each, float low) { return std::isfinite(each) && each >= low && each <= 1.0F; };
    const bool ratios = within(value.leftRatio, -1.0F) && within(value.rightRatio, -1.0F) && value.leftRatio != 0.0F && value.rightRatio != 0.0F;
    if (!within(value.forward, -1.0F) || !ratios || !within(value.brake, 0.0F)) {
        throw std::invalid_argument("The \"forward\" input of a 3D tracked vehicle goes from -1 to 1, its \"leftRatio\" and \"rightRatio\" from -1 to 1 without 0, and its \"brake\" from 0 to 1.");
    }

    input = value;
    motion->setInput(input);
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

Body TrackedVehicle3D::getBody() const {
    requireLive();
    return body;
}

} // namespace haylen::physics3d
