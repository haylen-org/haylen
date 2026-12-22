#include "content/StoresService.hpp"

#include <format>
#include <utility>

#include "content/ProcessStores.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::content {

StoresService::StoresService(const core::LifetimesService& owners) : lifetimes(owners), entries([](const std::shared_ptr<const ProcessStores::Store>& store) { ProcessStores::getShared().remove(*store); }) {}

HaylenHandle StoresService::add(StoreClient store, HaylenOwner owner) {
    if (!store.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A content store needs the object that opens its files.");
    }

    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    std::shared_ptr<const ProcessStores::Store> added = ProcessStores::getShared().add(store);
    return entries.add(std::move(added), lifetime);
}

void StoresService::remove(HaylenHandle store) {
    entries.remove(store, std::format("The content store {}", store));
}

} // namespace haylen::content
