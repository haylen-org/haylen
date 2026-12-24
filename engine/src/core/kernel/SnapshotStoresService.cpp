#include "core/kernel/SnapshotStoresService.hpp"

#include <format>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

HaylenHandle SnapshotStoresService::create(HaylenOwner owner, const SnapshotStoresClient::Options& options) {
    if (options.capacity > Snapshots::kMaxSteps) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("A store of snapshots keeps at most {} steps, so it makes no room for {}.", Snapshots::kMaxSteps, options.capacity));
    }

    auto store = std::make_shared<Store>(events, lifetimes);
    store->snapshots.reserve(options.capacity);
    return stores.add(std::move(store), lifetimes.toLifetime(owner));
}

void SnapshotStoresService::release(HaylenHandle store) {
    stores.remove(store, std::format("The store {} of snapshots", store));
}

HaylenHandle SnapshotStoresService::add(HaylenHandle store, std::string_view name, SnapshotPartClient part, HaylenOwner owner) {
    return require(store)->service.add(name, part, owner);
}

void SnapshotStoresService::remove(HaylenHandle store, HaylenHandle part) {
    require(store)->service.remove(part);
}

std::uint64_t SnapshotStoresService::save(HaylenHandle store, std::uint64_t step) {
    return require(store)->service.save(step);
}

void SnapshotStoresService::restore(HaylenHandle store, std::uint64_t step) {
    require(store)->service.restore(step);
}

void SnapshotStoresService::discard(HaylenHandle store, std::uint64_t before) {
    require(store)->service.discard(before);
}

std::uint64_t SnapshotStoresService::getHash(HaylenHandle store, std::uint64_t step) {
    return require(store)->service.getHash(step);
}

void SnapshotStoresService::getHashes(HaylenHandle store, std::uint64_t step, HaylenSink hashes) {
    require(store)->service.getHashes(step, hashes);
}

std::shared_ptr<SnapshotStoresService::Store> SnapshotStoresService::require(HaylenHandle store) const {
    const std::shared_ptr<Store>* found = stores.find(store);
    if (found == nullptr) {
        throw ContractError(HAYLEN_RESULT_STALE, std::format("The store {} of snapshots was released, or its owner ended.", store));
    }

    return *found;
}

} // namespace haylen::core
