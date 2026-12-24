#include "3d/procedural/Booleans3DService.hpp"

#include "3d/procedural/GuardedBoolean3D.hpp"
#include "haylen/3d/procedural/Booleans3DClient.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::procedural3d {

Booleans3DService::Booleans3DService() = default;

Booleans3DService::~Booleans3DService() = default;

void Booleans3DService::start(core::LifetimesClient lifetimes) {
    registry = std::make_unique<core::ContractRegistry<Boolean3DClient>>(Booleans3DClient::kName, lifetimes);
    registry->setLeaving([this](HaylenHandle handle) { leave(handle); });
}

void Booleans3DService::stop() noexcept {
    while (!order.empty()) {
        leave(order.back());
    }

    registry.reset();
}

HaylenHandle Booleans3DService::add(Boolean3DClient boolean, HaylenOwner owner) {
    const HaylenHandle handle = registry->add(boolean, owner);
    guarded.insert_or_assign(handle, std::make_unique<GuardedBoolean3D>(boolean));
    order.push_back(handle);
    return handle;
}

void Booleans3DService::remove(HaylenHandle boolean) {
    registry->remove(boolean);
}

Boolean3DClient Booleans3DService::getLatest() {
    if (order.empty()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "Combining meshes needs the plugin \"haylen.procedural3d.manifold\", which is off by default. Add it to \"engine.add\" in \"haylen.json\" to use it.");
    }

    return guarded.at(order.back())->getClient();
}

void Booleans3DService::leave(HaylenHandle boolean) noexcept {
    std::erase(order, boolean);
    if (const auto found = guarded.find(boolean); found != guarded.end()) {
        found->second->close();
    }
}

} // namespace haylen::procedural3d
