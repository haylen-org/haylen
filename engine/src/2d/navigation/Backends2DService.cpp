#include "2d/navigation/Backends2DService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "2d/navigation/ContractBackend2D.hpp"
#include "2d/navigation/LentBackend2D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/navigation/BackendRegistry2D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::navigation2d {

Backends2DService::Backends2DService(BackendRegistry2D& registry) noexcept : backends(registry) {}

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
    std::shared_ptr<ContractBackend2D> contracted;
    try {
        contracted = std::make_shared<ContractBackend2D>(backend);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const std::string name(contracted->getName());
    if (backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A 2D navigation backend named \"{}\" is registered already.", name));
    }

    const std::shared_ptr<core::PluginCalls> calls = contracted->getCalls();
    backends.add(std::move(contracted));
    const HaylenHandle handle = next++;
    added.emplace(handle, Added{.name = name, .calls = calls, .ending = lifetime.onEnd([this, handle] { leave(handle); })});
    return handle;
}

void Backends2DService::remove(HaylenHandle backend) {
    if (!added.contains(backend)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The 2D navigation backend {} was removed or never added.", backend));
    }

    leave(backend);
}

// A backend that a plugin added answers its own object, and a backend of the engine is lent once and stays lent while it is registered.
Backend2DClient Backends2DService::find(std::string_view name) {
    if (!backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No 2D navigation backend is named \"{}\".", name));
    }

    std::shared_ptr<Backend2D> backend = backends.get(name);
    if (const auto* contracted = dynamic_cast<const ContractBackend2D*>(backend.get())) {
        return contracted->getClient();
    }

    auto found = lent.find(name);
    if (found == lent.end()) {
        found = lent.emplace(std::string(name), std::make_unique<LentBackend2D>(std::move(backend), jobs)).first;
    }

    return found->second->getClient();
}

void Backends2DService::leave(HaylenHandle backend) noexcept {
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

} // namespace haylen::navigation2d
