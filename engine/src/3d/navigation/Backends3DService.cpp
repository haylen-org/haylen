#include "3d/navigation/Backends3DService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "3d/navigation/ContractBackend3D.hpp"
#include "3d/navigation/LentBackend3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/navigation/BackendRegistry3D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::navigation3d {

Backends3DService::Backends3DService(BackendRegistry3D& registry) noexcept : backends(registry) {}

Backends3DService::~Backends3DService() = default;

void Backends3DService::stop() noexcept {
    while (!added.empty()) {
        leave(added.begin()->first);
    }

    lent.clear();
    lifetimes = nullptr;
    jobs = nullptr;
}

HaylenHandle Backends3DService::add(Backend3DClient backend, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    std::shared_ptr<ContractBackend3D> contracted;
    try {
        contracted = std::make_shared<ContractBackend3D>(backend, *jobs);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const std::string name(contracted->getName());
    if (backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A 3D navigation backend named \"{}\" is registered already.", name));
    }

    const std::shared_ptr<core::PluginCalls> calls = contracted->getCalls();
    backends.add(std::move(contracted));
    const HaylenHandle handle = next++;
    added.emplace(handle, Added{.name = name, .calls = calls, .ending = lifetime.onEnd([this, handle] { leave(handle); })});
    return handle;
}

void Backends3DService::remove(HaylenHandle backend) {
    if (!added.contains(backend)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The 3D navigation backend {} was removed or never added.", backend));
    }

    leave(backend);
}

// A backend that a plugin added answers its own object, and a backend of the engine is lent once and stays lent while it is registered.
Backend3DClient Backends3DService::find(std::string_view name) {
    if (!backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No 3D navigation backend is named \"{}\". Add the plugin that adds it to the app.", name));
    }

    std::shared_ptr<Backend3D> backend = backends.get(name);
    if (const auto* contracted = dynamic_cast<const ContractBackend3D*>(backend.get())) {
        return contracted->getClient();
    }

    auto found = lent.find(name);
    if (found == lent.end()) {
        found = lent.emplace(std::string(name), std::make_unique<LentBackend3D>(std::move(backend), jobs)).first;
    }

    return found->second->getClient();
}

void Backends3DService::leave(HaylenHandle backend) noexcept {
    const auto found = added.find(backend);
    if (found == added.end()) {
        return;
    }

    Added leaving = std::move(found->second);
    added.erase(found);
    leaving.ending.disconnect();
    if (backends.contains(leaving.name)) {
        backends.remove(leaving.name);
    }

    leaving.calls->close();
}

} // namespace haylen::navigation3d
