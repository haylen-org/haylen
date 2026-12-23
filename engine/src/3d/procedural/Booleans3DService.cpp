#include "3d/procedural/Booleans3DService.hpp"

#include "haylen/3d/procedural/Booleans3DClient.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::procedural3d {

void Booleans3DService::start(core::LifetimesClient lifetimes) {
    registry = std::make_unique<core::ContractRegistry<Boolean3DClient>>(Booleans3DClient::kName, lifetimes);
    registry->setLeaving([this](HaylenHandle handle) { std::erase(order, handle); });
}

void Booleans3DService::stop() noexcept {
    registry.reset();
    order.clear();
}

HaylenHandle Booleans3DService::add(Boolean3DClient boolean, HaylenOwner owner) {
    const HaylenHandle handle = registry->add(boolean, owner);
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

    return registry->get(order.back());
}

} // namespace haylen::procedural3d
