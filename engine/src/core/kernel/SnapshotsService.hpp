#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/core/Connection.hpp"
#include "haylen/core/SlotMap.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/SnapshotsProvider.hpp"

namespace haylen::core {

class LifetimesService;

// The provider of `haylen.core.Snapshots` for one engine, which adds the parts of plugins to the snapshots of the engine under the owners they name.
class SnapshotsService final : public SnapshotsProvider {
  public:
    SnapshotsService(Snapshots& engineSnapshots, const LifetimesService& owners) noexcept : snapshots(engineSnapshots), lifetimes(owners) {}

    [[nodiscard]] HaylenHandle add(std::string_view name, SnapshotPartClient part, HaylenOwner owner) override;
    void remove(HaylenHandle part) override;
    [[nodiscard]] std::uint64_t save(std::uint64_t step) override;
    void restore(std::uint64_t step) override;
    void discard(std::uint64_t before) override;
    [[nodiscard]] std::uint64_t getHash(std::uint64_t step) override;
    void getHashes(std::uint64_t step, HaylenSink hashes) override;
    void setResimulating(bool value) override;
    [[nodiscard]] bool isResimulating() noexcept override;
    void setSimulating(bool value) noexcept override;
    [[nodiscard]] bool isSimulating() noexcept override;

  private:
    Snapshots& snapshots;
    const LifetimesService& lifetimes;
    SlotMap<Connection> parts;
};

} // namespace haylen::core
