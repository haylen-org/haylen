#include "2d/physics/LentBackend2D.hpp"

#include <memory>

#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/LentSimulation2D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics2d {

std::string_view LentBackend2D::getName() noexcept {
    return backend->getName();
}

PhysicsCapabilities2D LentBackend2D::getCapabilities() noexcept {
    return backend->getCapabilities();
}

Simulation2DClient LentBackend2D::createSimulation(const Simulation2DClient::Settings& options) {
    const WorldSettings2D settings = ContractTypes2D::fromContract(options);
    std::unique_ptr<Simulation2D> simulation = core::ContractError::asInvalidResult([this, &settings] { return backend->createSimulation(settings, jobs); });
    return LentSimulation2D::lend(std::move(simulation), shapes);
}

} // namespace haylen::physics2d
