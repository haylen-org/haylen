#include "3d/physics/Vehicles3DService.hpp"

#include <format>
#include <memory>
#include <optional>
#include <utility>
#include <variant>

#include "3d/nodes/NodeKeys3D.hpp"
#include "3d/physics/Shapes3DService.hpp"
#include "3d/physics/Worlds3DService.hpp"
#include "core/ContractEnums.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/Vehicle3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/NodeKeys.hpp"

namespace haylen::physics3d {

Vehicles3DService::Vehicles3DService(Physics3DPlugin& owner, Worlds3DService& worldsService, Shapes3DService& lender) noexcept : VehiclesService(worldsService), plugin(owner), shapes(lender) {}

void Vehicles3DService::collect(const World& world, std::vector<Vehicle>& vehicles) const {
    vehicles.insert(vehicles.end(), world.wheeledVehicles.begin(), world.wheeledVehicles.end());
    vehicles.insert(vehicles.end(), world.trackedVehicles.begin(), world.trackedVehicles.end());
}

Vehicles3DClient::WheeledOptions Vehicles3DService::getDefaultWheeledOptions() noexcept {
    WheeledVehicle3D::Options defaults;
    defaults.wheels.emplace_back();
    defaults.differentials.emplace_back();
    defaults.antiRollBars.emplace_back();
    return ContractTypes3D::toShapeless(defaults, wheeledLists);
}

Vehicles3DClient::TrackedOptions Vehicles3DService::getDefaultTrackedOptions() noexcept {
    TrackedVehicle3D::Options defaults;
    defaults.wheels.emplace_back();
    return ContractTypes3D::toShapeless(defaults, trackedLists);
}

HaylenHandle Vehicles3DService::addWheeled(HaylenHandle world, HaylenOwner owner, const Vehicles3DClient::WheeledOptions& options) {
    static_cast<void>(core::ContractEnums::check(options.gearbox.mode, "mode of a gearbox"));
    WheeledVehicle3D::Options made = ContractTypes3D::fromShapeless(options);
    made.shape = shapes.require(options.shape);
    return make<WheeledVehicle3D>(world, owner, std::move(made));
}

HaylenHandle Vehicles3DService::addTracked(HaylenHandle world, HaylenOwner owner, const Vehicles3DClient::TrackedOptions& options) {
    static_cast<void>(core::ContractEnums::check(options.gearbox.mode, "mode of a gearbox"));
    TrackedVehicle3D::Options made = ContractTypes3D::fromShapeless(options);
    made.shape = shapes.require(options.shape);
    return make<TrackedVehicle3D>(world, owner, std::move(made));
}

void Vehicles3DService::remove(HaylenHandle world, HaylenHandle vehicle) {
    if (const nodes3d::Node3D node = findNode(world, vehicle); node.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The 3D vehicle {} belongs to the node \"{}\", which builds it again. Remove the component \"vehicle3d\" of the node instead.", vehicle, node.getPath()));
    }

    VehiclesService::remove(world, vehicle);
}

nodes3d::Node3D Vehicles3DService::findNode(HaylenHandle world, HaylenHandle vehicle) const {
    return plugin.findNode(std::visit([](const auto* known) { return known->getBody(); }, require(world, vehicle)));
}

Vehicles3DClient::VehicleOfWorld Vehicles3DService::findOfNode(std::uint64_t tree, std::uint64_t node) {
    const std::shared_ptr<nodes3d::NodeTree3D> found = nodes3d::NodeKeys3D::requireTree(getEngine(), tree);
    const nodes::Node holder = nodes::NodeKeys::require(*found, node);
    const nodes::Component component = holder.findComponent(plugin.getVehicleType());
    if (!component.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The node \"{}\" holds no \"vehicle3d\" component. Add the component to the node first.", holder.getPath()));
    }

    const std::optional<physics3d::Body> chassis = Vehicle3D(component).getBody();
    if (!chassis || !chassis->isValid()) {
        return {};
    }

    return {.world = getWorlds().getHandle(chassis->getWorld()), .vehicle = chassis->getId()};
}

Vehicles3DClient::Input Vehicles3DService::toContract(const WheeledVehicle3D::Input& input) noexcept {
    const TrackedVehicle3D::Input other;
    return {.forward = input.forward, .right = input.right, .brake = input.brake, .handBrake = input.handBrake, .leftRatio = other.leftRatio, .rightRatio = other.rightRatio};
}

Vehicles3DClient::Input Vehicles3DService::toContract(const TrackedVehicle3D::Input& input) noexcept {
    const WheeledVehicle3D::Input other;
    return {.forward = input.forward, .right = other.right, .brake = input.brake, .handBrake = other.handBrake, .leftRatio = input.leftRatio, .rightRatio = input.rightRatio};
}

Vehicles3DClient::Input Vehicles3DService::getInput(HaylenHandle world, HaylenHandle vehicle) {
    return visit(world, vehicle, [](const auto* asked) { return toContract(asked->getInput()); });
}

void Vehicles3DService::drive(WheeledVehicle3D& vehicle, const Vehicles3DClient::Input& input) {
    vehicle.setInput({.forward = input.forward, .right = input.right, .brake = input.brake, .handBrake = input.handBrake});
}

void Vehicles3DService::drive(TrackedVehicle3D& vehicle, const Vehicles3DClient::Input& input) {
    vehicle.setInput({.forward = input.forward, .leftRatio = input.leftRatio, .rightRatio = input.rightRatio, .brake = input.brake});
}

void Vehicles3DService::setInput(HaylenHandle world, HaylenHandle vehicle, const Vehicles3DClient::Input& input) {
    const nodes3d::Node3D node = findNode(world, vehicle);
    if (!node.isValid()) {
        visit(world, vehicle, [&input](auto* driven) { drive(*driven, input); });
        return;
    }

    // clang-format off
    physics::WorldCalls::run([&] {
        Vehicle3D(node.findComponent(plugin.getVehicleType())).setInput({.forward = input.forward, .right = input.right, .brake = input.brake, .handBrake = input.handBrake, .leftRatio = input.leftRatio, .rightRatio = input.rightRatio});
    });
    // clang-format on
}

float Vehicles3DService::getSteering(HaylenHandle world, HaylenHandle vehicle) {
    const Vehicle asked = require(world, vehicle);
    const auto* wheeled = std::get_if<WheeledVehicle3D*>(&asked);
    if (wheeled == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The 3D vehicle {} runs on tracks, which steer by the ratios of its input, so it has no steering to read.", vehicle));
    }

    return (*wheeled)->getSteering();
}

float Vehicles3DService::getEngineRPM(HaylenHandle world, HaylenHandle vehicle) {
    return visit(world, vehicle, [](const auto* asked) { return asked->getEngineRPM(); });
}

std::int32_t Vehicles3DService::getGear(HaylenHandle world, HaylenHandle vehicle) {
    return visit(world, vehicle, [](const auto* asked) { return static_cast<std::int32_t>(asked->getGear()); });
}

void Vehicles3DService::setGear(HaylenHandle world, HaylenHandle vehicle, std::int32_t gear) {
    visit(world, vehicle, [gear](auto* shifted) { shifted->setGear(gear); });
}

std::uint64_t Vehicles3DService::getWheelCount(HaylenHandle world, HaylenHandle vehicle) {
    return visit(world, vehicle, [](const auto* asked) { return static_cast<std::uint64_t>(asked->getWheelCount()); });
}

WheeledVehicleMotion3DClient::WheelState Vehicles3DService::getWheel(HaylenHandle world, HaylenHandle vehicle, std::uint64_t index) {
    return visit(world, vehicle, [index](const auto* asked) { return ContractTypes3D::toContract(asked->getWheel(static_cast<std::size_t>(index))); });
}

} // namespace haylen::physics3d
