#include "3d/physics/ContractBackend3D.hpp"

#include <format>
#include <stdexcept>
#include <variant>

#include "3d/physics/ContractShape3D.hpp"
#include "3d/physics/ContractSimulation3D.hpp"
#include "3d/physics/ContractSoftBodyShape3D.hpp"
#include "3d/physics/ContractTypes3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics3d {

// The name and the capabilities are kept as the backend is added, since both stay the same while it lives.
ContractBackend3D::ContractBackend3D(Backend3DClient backend) : client(backend), name(backend.getName()), described(std::format("3D physics backend \"{}\"", name)), capabilities(backend.getCapabilities()) {
    if (name.empty()) {
        throw std::invalid_argument("A 3D physics backend of a plugin has no name, and the app chooses a backend by its name.");
    }

    if (const auto mismatch = client.findMismatch(capabilities)) {
        throw std::invalid_argument(core::ContractCapabilities::describe(described, "table", *mismatch));
    }
}

PhysicsCapabilities3D ContractBackend3D::getCapabilities() const noexcept {
    return capabilities;
}

std::string_view ContractBackend3D::getName() const noexcept {
    return name;
}

std::unique_ptr<Simulation3D> ContractBackend3D::createSimulation(const WorldSettings3D& settings, core::JobSystem*) {
    const Simulation3DClient::Settings crossing = ContractTypes3D::toContract(settings);
    return core::ContractError::asInvalidArgument([this, &crossing] { return calls->run([&] { return hold(client.createSimulation(crossing)); }); });
}

std::unique_ptr<Simulation3D> ContractBackend3D::hold(Simulation3DClient simulation) const {
    if (const auto mismatch = simulation.findMismatch(capabilities)) {
        simulation.release();
        throw core::ContractError(HAYLEN_RESULT_FAILED, core::ContractCapabilities::describe(described, "simulation", *mismatch));
    }

    return std::make_unique<ContractSimulation3D>(simulation, name, capabilities, described);
}

// The lists of the settings live on the stack of the call, since shapes are made on any thread, and the shape reads its facts inside the call that made it, for which the plugin waits before its backend leaves.
std::shared_ptr<const CollisionShape3D> ContractBackend3D::buildShape(const CollisionShape3D::Settings& settings) const {
    core::ContractCapabilities::require(capabilities.mutableCompounds || !std::holds_alternative<CollisionShape3D::MutableCompound>(settings.geometry), described, Simulation3DClient::kWithoutMutableCompounds);
    ContractTypes3D::ShapeLists lists;
    const Backend3DClient::ShapeSettings crossing = ContractTypes3D::toContract(settings, lists);
    return core::ContractError::asInvalidArgument([this, &crossing, &settings] { return calls->run([&] { return std::make_shared<const ContractShape3D>(client.createShape(crossing), settings, name); }); });
}

std::shared_ptr<const SoftBodyShape3D> ContractBackend3D::buildSoftBodyShape(const SoftBodyShape3D::Settings& settings) const {
    core::ContractCapabilities::require(capabilities.softBodies, described, Simulation3DClient::kWithoutSoftBodies);
    ContractTypes3D::SoftBodyShapeLists lists;
    const Backend3DClient::SoftBodyShapeSettings crossing = ContractTypes3D::toContract(settings, lists);
    const SoftBodyShape3DClient shape = core::ContractError::asInvalidArgument([this, &crossing] { return calls->run([&] { return client.createSoftBodyShape(crossing); }); });
    return std::make_shared<const ContractSoftBodyShape3D>(shape, settings, name);
}

} // namespace haylen::physics3d
