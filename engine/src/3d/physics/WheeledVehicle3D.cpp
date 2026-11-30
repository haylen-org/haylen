#include "haylen/3d/physics/WheeledVehicle3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/physics/CharacterChecks3D.hpp"
#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3D.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

// The chassis is a body of the world that the vehicle owns, so the world counts it and the vehicle takes it out again.
WheeledVehicle3D::WheeledVehicle3D(World& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    QueryValidator3D::checkTransform({.position = options.position, .rotation = options.rotation});
    options.rotation = options.rotation.getNormalized();
    Body::Options chassis;
    chassis.shape = options.shape;
    chassis.position = options.position;
    chassis.rotation = options.rotation;
    chassis.mass = options.mass;
    chassis.centerOfMass = options.centerOfMass;
    chassis.filter.category = options.category;
    chassis.filter.mask = options.mask;
    body = world.addBody(chassis);
    motion = world.changeSimulation().createWheeledVehicle(body.getId(), options);
}

WheeledVehicle3D::~WheeledVehicle3D() {
    destroy();
}

// The motion lets go of the chassis before the chassis leaves the world.
void WheeledVehicle3D::destroy() noexcept {
    if (motion == nullptr) {
        return;
    }

    motion.reset();
    world.changeSimulation().destroyBody(body.getId());
    world.forgetBody(body.getId());
}

void WheeledVehicle3D::check(const Options& value) const {
    if (value.shape == nullptr || !value.shape->isSolid()) {
        throw std::invalid_argument("The chassis of a 3D vehicle needs a shape with a volume, such as a box.");
    }

    CharacterChecks3D::checkUp(value.up);
    CharacterChecks3D::checkUp(value.forward);
    if (value.wheels.empty()) {
        throw std::invalid_argument("A 3D vehicle needs at least one wheel.");
    }

    for (const Wheel& wheel : value.wheels) {
        const std::array<float, 9> sizes{wheel.suspensionMinLength, wheel.suspensionMaxLength, wheel.suspensionFrequency, wheel.suspensionDamping, wheel.radius, wheel.width, wheel.maxSteerAngle, wheel.maxBrakeTorque, wheel.maxHandBrakeTorque};
        const bool finite = std::ranges::all_of(sizes, [](float each) { return std::isfinite(each) && each >= 0.0F; }) && wheel.position.isFinite();
        if (!finite || wheel.radius <= 0.0F || wheel.suspensionMaxLength < wheel.suspensionMinLength) {
            throw std::invalid_argument("The wheels of a 3D vehicle need finite positions, a radius above zero, a \"suspensionMaxLength\" of at least the \"suspensionMinLength\" and sizes, springs, steering and brakes of zero or more.");
        }
    }

    const auto inRange = [&value](std::size_t index) { return index < value.wheels.size(); };
    const auto fits = [&inRange](const std::optional<std::size_t>& index) { return !index || inRange(*index); };
    const bool differentialsFit = std::ranges::all_of(value.differentials, [&](const Differential& each) { return (each.leftWheel || each.rightWheel) && fits(each.leftWheel) && fits(each.rightWheel) && each.leftWheel != each.rightWheel; });
    const bool barsFit = std::ranges::all_of(value.antiRollBars, [&](const AntiRollBar& each) { return inRange(each.leftWheel) && inRange(each.rightWheel); });
    if (!differentialsFit || !barsFit) {
        throw std::invalid_argument("The differentials and anti-roll bars of a 3D vehicle name two different wheels, or a differential one wheel, by their places in the list of wheels.");
    }

    const VehicleGearbox3D& gearbox = value.gearbox;
    if (gearbox.gearRatios.empty() || std::ranges::any_of(gearbox.gearRatios, [](float each) { return !std::isfinite(each) || each <= 0.0F; }) || std::ranges::any_of(gearbox.reverseGearRatios, [](float each) { return !std::isfinite(each) || each >= 0.0F; })) {
        throw std::invalid_argument("The gearbox of a 3D vehicle needs at least one gear with a ratio above zero, and reverse gears with ratios below zero.");
    }

    const VehicleEngine3D& engine = value.engine;
    if (!std::isfinite(engine.maxTorque) || engine.maxTorque < 0.0F || !(engine.minRPM > 0.0F && engine.minRPM < engine.maxRPM) || !std::isfinite(engine.maxRPM)) {
        throw std::invalid_argument("The engine of a 3D vehicle needs a \"maxTorque\" of zero or more and a \"minRPM\" above zero and below its \"maxRPM\".");
    }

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
    const auto forwardGears = static_cast<int>(options.gearbox.gearRatios.size());
    const auto reverseGears = static_cast<int>(options.gearbox.reverseGearRatios.size());
    if (value > forwardGears || value < -reverseGears) {
        throw std::invalid_argument("The gearbox of the 3D vehicle has no such gear.");
    }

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
    if (state.groundId) {
        const Body ground{&world, world.getKey(), *state.groundId};
        if (ground.isValid()) {
            state.ground = ground;
        }
    }

    return state;
}

Body WheeledVehicle3D::getBody() const {
    requireLive();
    return body;
}

} // namespace haylen::physics3d
