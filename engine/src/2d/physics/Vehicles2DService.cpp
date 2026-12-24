#include "2d/physics/Vehicles2DService.hpp"

#include <array>
#include <format>
#include <optional>
#include <variant>

#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics2d {

Vehicles2DService::Vehicles2DService(Worlds2DService& worldsService) noexcept : VehiclesService(worldsService) {}

void Vehicles2DService::collect(const PhysicsWorld2D& world, std::vector<Vehicle>& vehicles) const {
    vehicles.insert(vehicles.end(), world.vehicles.begin(), world.vehicles.end());
    vehicles.insert(vehicles.end(), world.topDownVehicles.begin(), world.topDownVehicles.end());
}

Vehicles2DClient::Options Vehicles2DService::getDefaultOptions() noexcept {
    const Vehicle2D::Options defaults;
    return {
        .position = defaults.position,
        .chassisSize = defaults.chassisSize,
        .wheelRadius = defaults.wheelRadius,
        .rearWheel = defaults.rearWheel,
        .frontWheel = defaults.frontWheel,
        .density = defaults.density,
        .wheelDensity = defaults.wheelDensity,
        .wheelFriction = defaults.wheelFriction,
        .suspensionFrequency = defaults.suspensionFrequency,
        .suspensionDamping = defaults.suspensionDamping,
        .suspensionTravel = defaults.suspensionTravel,
        .acceleration = defaults.acceleration,
        .topSpeed = defaults.topSpeed,
        .brakeAcceleration = defaults.brakeAcceleration,
        .airControl = defaults.airControl,
        .antiRoll = defaults.antiRoll,
        .drive = ContractTypes2D::toEnum<Vehicles2DClient::Drive>(defaults.drive),
        .filter = ContractTypes2D::toContract(defaults.filter),
        .bullet = defaults.bullet,
    };
}

Vehicles2DClient::TopDownOptions Vehicles2DService::getDefaultTopDownOptions() noexcept {
    const TopDownVehicle2D::Options defaults;
    return {
        .position = defaults.position,
        .rotation = defaults.rotation,
        .size = defaults.size,
        .density = defaults.density,
        .friction = defaults.friction,
        .restitution = defaults.restitution,
        .frontAxle = defaults.frontAxle,
        .rearAxle = defaults.rearAxle,
        .acceleration = defaults.acceleration,
        .reverseAcceleration = defaults.reverseAcceleration,
        .topSpeed = defaults.topSpeed,
        .reverseSpeed = defaults.reverseSpeed,
        .brakeAcceleration = defaults.brakeAcceleration,
        .grip = defaults.grip,
        .handBrakeGrip = defaults.handBrakeGrip,
        .maxSteerAngle = defaults.maxSteerAngle,
        .steeringSpeed = defaults.steeringSpeed,
        .highSpeedLock = defaults.highSpeedLock,
        .rollingDrag = defaults.rollingDrag,
        .angularDamping = defaults.angularDamping,
        .drive = ContractTypes2D::toEnum<Vehicles2DClient::Drive>(defaults.drive),
        .filter = ContractTypes2D::toContract(defaults.filter),
        .bullet = defaults.bullet,
    };
}

HaylenHandle Vehicles2DService::add(HaylenHandle world, HaylenOwner owner, const Vehicles2DClient::Options& options) {
    // clang-format off
    return make<Vehicle2D>(world, owner, {
        .position = options.position,
        .chassisSize = options.chassisSize,
        .wheelRadius = options.wheelRadius,
        .rearWheel = options.rearWheel,
        .frontWheel = options.frontWheel,
        .density = options.density,
        .wheelDensity = options.wheelDensity,
        .wheelFriction = options.wheelFriction,
        .suspensionFrequency = options.suspensionFrequency,
        .suspensionDamping = options.suspensionDamping,
        .suspensionTravel = options.suspensionTravel,
        .acceleration = options.acceleration,
        .topSpeed = options.topSpeed,
        .brakeAcceleration = options.brakeAcceleration,
        .centerOfMass = options.hasCenterOfMass ? std::optional(options.centerOfMass) : std::nullopt,
        .airControl = options.airControl,
        .antiRoll = options.antiRoll,
        .drive = core::ContractEnums::convert<Vehicle2D::Drive>(options.drive, "drive of a vehicle"),
        .filter = ContractTypes2D::fromContract(options.filter),
        .bullet = options.bullet,
    });
    // clang-format on
}

HaylenHandle Vehicles2DService::addTopDown(HaylenHandle world, HaylenOwner owner, const Vehicles2DClient::TopDownOptions& options) {
    // clang-format off
    return make<TopDownVehicle2D>(world, owner, {
        .position = options.position,
        .rotation = options.rotation,
        .size = options.size,
        .density = options.density,
        .friction = options.friction,
        .restitution = options.restitution,
        .frontAxle = options.frontAxle,
        .rearAxle = options.rearAxle,
        .acceleration = options.acceleration,
        .reverseAcceleration = options.reverseAcceleration,
        .topSpeed = options.topSpeed,
        .reverseSpeed = options.reverseSpeed,
        .brakeAcceleration = options.brakeAcceleration,
        .grip = options.grip,
        .handBrakeGrip = options.handBrakeGrip,
        .maxSteerAngle = options.maxSteerAngle,
        .steeringSpeed = options.steeringSpeed,
        .highSpeedLock = options.highSpeedLock,
        .rollingDrag = options.rollingDrag,
        .angularDamping = options.angularDamping,
        .drive = core::ContractEnums::convert<Vehicle2D::Drive>(options.drive, "drive of a vehicle"),
        .filter = ContractTypes2D::fromContract(options.filter),
        .bullet = options.bullet,
    });
    // clang-format on
}

Vehicles2DClient::Input Vehicles2DService::readInput(const Vehicle2D& vehicle) noexcept {
    return {.forward = vehicle.getForward(), .brake = vehicle.getBrake()};
}

Vehicles2DClient::Input Vehicles2DService::readInput(const TopDownVehicle2D& vehicle) noexcept {
    return {.forward = vehicle.getForward(), .right = vehicle.getRight(), .brake = vehicle.getBrake(), .handBrake = vehicle.isHandBrake()};
}

Vehicles2DClient::Input Vehicles2DService::getInput(HaylenHandle world, HaylenHandle vehicle) {
    return visit(world, vehicle, [](const auto* asked) { return readInput(*asked); });
}

void Vehicles2DService::drive(Vehicle2D& vehicle, const Vehicles2DClient::Input& input) {
    vehicle.setForward(input.forward);
    vehicle.setBrake(input.brake);
}

void Vehicles2DService::drive(TopDownVehicle2D& vehicle, const Vehicles2DClient::Input& input) {
    vehicle.setForward(input.forward);
    vehicle.setRight(input.right);
    vehicle.setBrake(input.brake);
    vehicle.setHandBrake(input.handBrake);
}

void Vehicles2DService::setInput(HaylenHandle world, HaylenHandle vehicle, const Vehicles2DClient::Input& input) {
    visit(world, vehicle, [&input](auto* driven) { drive(*driven, input); });
}

Vehicles2DClient::State Vehicles2DService::readState(const Vehicle2D& vehicle) {
    return {.speed = vehicle.getSpeed(), .onGround = vehicle.isOnGround()};
}

Vehicles2DClient::State Vehicles2DService::readState(const TopDownVehicle2D& vehicle) {
    return {.speed = vehicle.getSpeed(), .steeringAngle = vehicle.getSteeringAngle(), .slip = vehicle.getSlip(), .drifting = vehicle.isDrifting()};
}

Vehicles2DClient::State Vehicles2DService::getState(HaylenHandle world, HaylenHandle vehicle) {
    return visit(world, vehicle, [](const auto* asked) { return readState(*asked); });
}

Vehicles2DClient::Wheels Vehicles2DService::getWheels(HaylenHandle world, HaylenHandle vehicle) {
    const Vehicle asked = require(world, vehicle);
    const auto* side = std::get_if<Vehicle2D*>(&asked);
    if (side == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The 2D vehicle {} is seen from above, so its tires have no bodies.", vehicle));
    }

    const auto name = [](const Joint2D& joint) -> HaylenHandle { return joint.isValid() ? joint.getId() : 0; };
    const std::array<Joint2D, 2>& joints = (*side)->getJoints();
    return {.rearWheel = (*side)->getRearWheel().getId(), .frontWheel = (*side)->getFrontWheel().getId(), .rearJoint = name(joints[0]), .frontJoint = name(joints[1])};
}

} // namespace haylen::physics2d
