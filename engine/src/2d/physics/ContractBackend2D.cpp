#include "2d/physics/ContractBackend2D.hpp"

#include <format>
#include <stdexcept>

#include "2d/physics/ContractSimulation2D.hpp"
#include "2d/physics/ContractTypes2D.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics2d {

// The name and the capabilities are kept as the backend is added, since both stay the same while it lives.
ContractBackend2D::ContractBackend2D(Backend2DClient backend, Shapes2DService& lender) : client(backend), shapes(lender), name(backend.getName()), capabilities(backend.getCapabilities()) {
    if (name.empty()) {
        throw std::invalid_argument("A 2D physics backend of a plugin has no name, and the app chooses a backend by its name.");
    }
}

std::string_view ContractBackend2D::getName() const noexcept {
    return name;
}

PhysicsCapabilities2D ContractBackend2D::getCapabilities() const noexcept {
    return capabilities;
}

std::unique_ptr<Simulation2D> ContractBackend2D::createSimulation(const WorldSettings2D& settings, core::JobSystem*) {
    const Simulation2DClient::Settings crossing = ContractTypes2D::toContract(settings);
    const Simulation2DClient simulation = core::ContractError::asInvalidArgument([this, &crossing] { return client.createSimulation(crossing); });
    const std::string described = std::format("2D physics backend \"{}\"", name);
    if (const auto mismatch = simulation.findMismatch(capabilities)) {
        simulation.release();
        throw core::ContractError(HAYLEN_RESULT_FAILED, core::ContractCapabilities::describe(described, "simulation", *mismatch));
    }

    return std::make_unique<ContractSimulation2D>(simulation, shapes, capabilities, described);
}

} // namespace haylen::physics2d
