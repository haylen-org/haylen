#include "2d/navigation/Backends2DService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "2d/navigation/ContractBackend2D.hpp"
#include "2d/navigation/LentBackend2D.hpp"
#include "haylen/2d/navigation/BackendRegistry2D.hpp"
#include "haylen/2d/navigation/Backends2DClient.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::navigation2d {

Backends2DService::Backends2DService(BackendRegistry2D& entries) noexcept : backends(entries) {}

Backends2DService::~Backends2DService() = default;

void Backends2DService::start(core::LifetimesClient lifetimes, core::JobSystem& jobSystem) {
    jobs = &jobSystem;
    registry = std::make_unique<core::ContractRegistry<Backend2DClient>>(Backends2DClient::kName, lifetimes);
    registry->setLeaving([this](HaylenHandle backend) { leave(backend); });
}

void Backends2DService::stop() noexcept {
    registry.reset();
    while (!added.empty()) {
        leave(added.begin()->first);
    }

    lent.clear();
    jobs = nullptr;
}

HaylenHandle Backends2DService::add(Backend2DClient backend, HaylenOwner owner) {
    std::shared_ptr<ContractBackend2D> contracted;
    try {
        contracted = std::make_shared<ContractBackend2D>(backend);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    std::string name(contracted->getName());
    if (backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A 2D navigation backend named \"{}\" is registered already.", name));
    }

    const HaylenHandle handle = registry->add(backend, owner);
    added.emplace(handle, Added{.name = std::move(name), .calls = contracted->getCalls(), .connection = backends.add(contracted, {})});
    return handle;
}

void Backends2DService::remove(HaylenHandle backend) {
    registry->remove(backend);
}

// A backend that a plugin added answers its own object, and a backend of the engine is lent once and stays lent until the plugin stops.
Backend2DClient Backends2DService::find(std::string_view name) {
    if (!backends.contains(name)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No 2D navigation backend is named \"{}\". Add the plugin that adds it to the app.", name));
    }

    std::shared_ptr<Backend2D> backend = backends.get(name);
    if (const auto* contracted = dynamic_cast<const ContractBackend2D*>(backend.get())) {
        return contracted->getClient();
    }

    std::unique_ptr<LentBackend2D>& kept = lent[backend.get()];
    if (kept == nullptr) {
        kept = std::make_unique<LentBackend2D>(std::move(backend), jobs);
    }

    return kept->getClient();
}

void Backends2DService::leave(HaylenHandle backend) noexcept {
    const auto found = added.find(backend);
    if (found == added.end()) {
        return;
    }

    Added leaving = std::move(found->second);
    added.erase(found);
    leaving.connection.disconnect();

    leaving.calls->close();
}

} // namespace haylen::navigation2d
