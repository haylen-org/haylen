#include "2d/physics/Backends2DService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "2d/physics/ContractBackend2D.hpp"
#include "2d/physics/LentBackend2D.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "haylen/2d/physics/Backends2DClient.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics2d {

Backends2DService::Backends2DService(BackendRegistry2D& entries, Worlds2DService& made, Shapes2DService& lender) noexcept : backends(entries), worlds(made), shapes(lender) {}

Backends2DService::~Backends2DService() = default;

void Backends2DService::start(core::LifetimesClient lifetimes, core::JobSystem& jobSystem) {
    jobs = &jobSystem;
    registry = std::make_unique<core::ContractRegistry<Backend2DClient>>(Backends2DClient::kName, lifetimes);
    registry->setLeaving([this](HaylenHandle backend) { leave(backend); });
}

void Backends2DService::stop() noexcept {
    registry.reset();
    while (!names.empty()) {
        leave(names.begin()->first);
    }

    lent.clear();
    jobs = nullptr;
}

HaylenHandle Backends2DService::add(Backend2DClient backend, HaylenOwner owner) {
    std::unique_ptr<ContractBackend2D> contracted;
    try {
        contracted = std::make_unique<ContractBackend2D>(backend, shapes);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    std::string name(contracted->getName());
    if (backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A 2D physics backend named \"{}\" is registered already.", name));
    }

    const HaylenHandle handle = registry->add(backend, owner);
    names.emplace(handle, std::move(name));
    backends.add(std::move(contracted));
    return handle;
}

void Backends2DService::remove(HaylenHandle backend) {
    registry->remove(backend);
}

// A backend that a plugin added answers its own object, and a backend of the engine is lent once and stays lent while it is registered.
Backend2DClient Backends2DService::find(std::string_view name) {
    if (!backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No 2D physics backend is named \"{}\". Add the plugin that adds it to the app.", name));
    }

    Backend2D& backend = backends.get(name);
    if (const auto* contracted = dynamic_cast<const ContractBackend2D*>(&backend)) {
        return contracted->getClient();
    }

    auto found = lent.find(name);
    if (found == lent.end()) {
        found = lent.emplace(std::string(name), std::make_unique<LentBackend2D>(backend, shapes, jobs)).first;
    }

    return found->second->getClient();
}

// The worlds of the backend end before the backend, since each of them holds a simulation that the backend made.
void Backends2DService::leave(HaylenHandle backend) noexcept {
    const auto found = names.find(backend);
    if (found == names.end()) {
        return;
    }

    const std::string name = std::move(found->second);
    names.erase(found);
    worlds.destroyWorlds(name);
    backends.remove(name);
}

} // namespace haylen::physics2d
