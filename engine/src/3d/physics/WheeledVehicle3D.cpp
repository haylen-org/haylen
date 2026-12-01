#include "haylen/3d/physics/WheeledVehicle3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/physics/VehicleHelper3D.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3D.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

// The chassis is a body of the world that the vehicle owns, so the world counts it and the vehicle takes it out again.
WheeledVehicle3D::WheeledVehicle3D(World& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    const Body::Options chassis = VehicleHelper3D::describeChassis(options);
    check(options);
    options.rotation = chassis.rotation;
    body = world.addBody(chassis);
    motion = world.changeSimulation().createWheeledVehicle(body.getId(), options);
    ending = world.addDestroyHook([this] { destroy(); });
}

WheeledVehicle3D::~WheeledVehicle3D() {
    destroy();
}

// The motion lets go of the chassis before the chassis leaves the world.
void WheeledVehicle3D::destroy() noexcept {
    if (motion == nullptr) {
        return;
    }

    world.removeDestroyHook(ending);
    ending = 0;
    motion.reset();
    world.changeSimulation().destroyBody(body.getId());
    world.forgetBody(body.getId());
}

void WheeledVehicle3D::check(const Options& value) const {
    for (const Wheel& wheel : value.wheels) {
        const std::array<float, 3> limits{wheel.maxSteerAngle, wheel.maxBrakeTorque, wheel.maxHandBrakeTorque};
        if (!VehicleHelper3D::isNonNegative(limits)) {
            throw std::invalid_argument("The \"maxSteerAngle\", \"maxBrakeTorque\" and \"maxHandBrakeTorque\" of the wheels of a 3D vehicle must be finite numbers of zero or more.");
        }

        if (!wheel.steeringAxis.isFinite() || wheel.steeringAxis.isZero()) {
            throw std::invalid_argument("The \"steeringAxis\" of a wheel of a 3D vehicle must be a finite direction that is not zero.");
        }
    }

    const auto inRange = [&value](std::size_t index) { return index < value.wheels.size(); };
    const auto fits = [&inRange](const std::optional<std::size_t>& index) { return !index || inRange(*index); };
    const bool differentialsFit = std::ranges::all_of(value.differentials, [&](const Differential& each) { return (each.leftWheel || each.rightWheel) && fits(each.leftWheel) && fits(each.rightWheel) && each.leftWheel != each.rightWheel; });
    const bool barsFit = std::ranges::all_of(value.antiRollBars, [&](const AntiRollBar& each) { return inRange(each.leftWheel) && inRange(each.rightWheel); });
    if (!differentialsFit || !barsFit) {
        throw std::invalid_argument("The differentials and anti-roll bars of a 3D vehicle name two different wheels, or a differential one wheel, by their places in the list of wheels.");
    }

    VehicleHelper3D::checkDrive(value.engine, value.gearbox);
    if (value.lean && value.wheels.size() != 2) {
        throw std::invalid_argument("A 3D motorcycle needs two wheels, the front wheel first.");
    }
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

void WheeledVehicle3D::setInput(const Input& value) {
    requireLive();
    const auto within = [](float each, float low) { return std::isfinite(each) && each >= low && each <= 1.0F; };
    if (!within(value.forward, -1.0F) || !within(value.right, -1.0F) || !within(value.brake, 0.0F) || !within(value.handBrake, 0.0F)) {
        throw std::invalid_argument("The \"forward\" and \"right\" inputs of a 3D vehicle go from -1 to 1, and its \"brake\" and \"handBrake\" from 0 to 1.");
    }

    input = value;
    motion->setInput(input);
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

Body WheeledVehicle3D::getBody() const {
    requireLive();
    return body;
}

} // namespace haylen::physics3d
