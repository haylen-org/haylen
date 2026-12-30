#include "3d/physics/LentBackend3D.hpp"

#include <memory>

#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/LentShape3D.hpp"
#include "3d/physics/LentSimulation3D.hpp"
#include "3d/physics/LentSoftBodyShape3D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics3d {

std::string_view LentBackend3D::getName() noexcept {
    return backend->getName();
}

PhysicsCapabilities3D LentBackend3D::getCapabilities() noexcept {
    return backend->getCapabilities();
}

Simulation3DClient LentBackend3D::createSimulation(const Simulation3DClient::Settings& options) {
    const WorldSettings3D settings = ContractTypes3D::fromContract(options);
    std::unique_ptr<Simulation3D> simulation = core::ContractError::asInvalidResult([this, &settings] { return backend->createSimulation(settings, jobs); });
    return LentSimulation3D::lend(std::move(simulation));
}

Shape3DClient LentBackend3D::createShape(const Backend3DClient::ShapeSettings& options) {
    const CollisionShape3D::Settings settings = core::ContractError::asInvalidResult([&options] { return ContractTypes3D::fromContract(options); });
    return LentShape3D::lend(core::ContractError::asInvalidResult([this, &settings] { return backend->createShape(settings); }));
}

SoftBodyShape3DClient LentBackend3D::createSoftBodyShape(const Backend3DClient::SoftBodyShapeSettings& options) {
    const SoftBodyShape3D::Settings settings = core::ContractError::asInvalidResult([&options] { return ContractTypes3D::fromContract(options); });
    return LentSoftBodyShape3D::lend(core::ContractError::asInvalidResult([this, &settings] { return backend->createSoftBodyShape(settings); }));
}

} // namespace haylen::physics3d
