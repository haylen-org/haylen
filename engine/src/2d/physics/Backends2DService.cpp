#include "2d/physics/Backends2DService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "2d/physics/ContractBackend2D.hpp"
#include "2d/physics/LentBackend2D.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::physics2d {

Backends2DService::Backends2DService(BackendRegistry2D& registry, Worlds2DService& made, Shapes2DService& lender) noexcept : backends(registry), worlds(made), shapes(lender) {}

Backends2DService::~Backends2DService() = default;

void Backends2DService::stop() noexcept {
    while (!added.empty()) {
        leave(added.begin()->first);
    }

    lent.clear();
    lifetimes = nullptr;
    jobs = nullptr;
}

HaylenHandle Backends2DService::add(Backend2DClient backend, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    std::unique_ptr<ContractBackend2D> contracted;
    try {
        contracted = std::make_unique<ContractBackend2D>(backend, shapes);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const std::string name(contracted->getName());
    if (backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A 2D physics backend named \"{}\" is registered already.", name));
    }

    backends.add(std::move(contracted));
    const HaylenHandle handle = next++;
    added.emplace(handle, Added{.name = name, .ending = lifetime.onEnd([this, handle] { leave(handle); })});
    return handle;
}

void Backends2DService::remove(HaylenHandle backend) {
    if (!added.contains(backend)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The 2D physics backend {} was removed or never added.", backend));
    }

    leave(backend);
}

// A backend that a plugin added answers its own object, and a backend of the engine is lent once and stays lent while it is registered.
Backend2DClient Backends2DService::find(std::string_view name) {
    if (!backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No 2D physics backend is named \"{}\".", name));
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
    const auto found = added.find(backend);
    if (found == added.end()) {
        return;
    }

    Added leaving = std::move(found->second);
    added.erase(found);
    leaving.ending.disconnect();
    worlds.destroyWorlds(leaving.name);
    backends.remove(leaving.name);
}

} // namespace haylen::physics2d
