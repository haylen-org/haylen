#include "2d/physics/ContractBackend2D.hpp"

#include <stdexcept>

#include "2d/physics/ContractSimulation2D.hpp"
#include "2d/physics/ContractTypes2D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics2d {

// The name is kept as the backend is added, since the registry knows the backend by it while it stays.
ContractBackend2D::ContractBackend2D(Backend2DClient backend, Shapes2DService& lender) : client(backend), shapes(lender), name(backend.getName()) {
    if (name.empty()) {
        throw std::invalid_argument("A 2D physics backend of a plugin has no name, and the app chooses a backend by its name.");
    }
}

std::string_view ContractBackend2D::getName() const noexcept {
    return name;
}

std::unique_ptr<Simulation2D> ContractBackend2D::createSimulation(const WorldSettings2D& settings, core::JobSystem*) {
    const Simulation2DClient::Settings crossing = ContractTypes2D::toContract(settings);
    const Simulation2DClient simulation = core::ContractError::asInvalidArgument([this, &crossing] { return client.createSimulation(crossing); });
    return std::make_unique<ContractSimulation2D>(simulation, shapes);
}

} // namespace haylen::physics2d
