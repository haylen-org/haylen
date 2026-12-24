#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "core/kernel/SnapshotsService.hpp"
#include "haylen/core/SnapshotStoresProvider.hpp"
#include "haylen/core/Snapshots.hpp"

namespace haylen::core {

class EventBus;
class LifetimesService;

// The provider of `haylen.core.SnapshotStores` for one engine, which keeps the snapshots of the further simulations of plugins, each until it is released or its owner ends.
class SnapshotStoresService final : public SnapshotStoresProvider {
  public:
    SnapshotStoresService(EventBus& bus, const LifetimesService& owners) noexcept : events(bus), lifetimes(owners) {}

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const SnapshotStoresClient::Options& options) override;
    void release(HaylenHandle store) override;
    [[nodiscard]] HaylenHandle add(HaylenHandle store, std::string_view name, SnapshotPartClient part, HaylenOwner owner) override;
    void remove(HaylenHandle store, HaylenHandle part) override;
    [[nodiscard]] std::uint64_t save(HaylenHandle store, std::uint64_t step) override;
    void restore(HaylenHandle store, std::uint64_t step) override;
    void discard(HaylenHandle store, std::uint64_t before) override;
    [[nodiscard]] std::uint64_t getHash(HaylenHandle store, std::uint64_t step) override;
    void getHashes(HaylenHandle store, std::uint64_t step, HaylenSink hashes) override;

  private:
    // The snapshots of one simulation with the service that answers for them as the one of the engine does for its own.
    struct Store {
        Store(EventBus& bus, const LifetimesService& owners) noexcept : snapshots(bus), service(snapshots, owners) {}

        Snapshots snapshots;
        SnapshotsService service;
    };

    // Returns the store, which the caller holds while a part runs, since a part may release it. Throws `ContractError` with `HAYLEN_RESULT_STALE` for a store that was released.
    [[nodiscard]] std::shared_ptr<Store> require(HaylenHandle store) const;

    EventBus& events;
    const LifetimesService& lifetimes;
    OwnedEntries<std::shared_ptr<Store>> stores{[](const std::shared_ptr<Store>&) {}};
};

} // namespace haylen::core
