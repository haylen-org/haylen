#include "core/kernel/SnapshotsService.hpp"

#include <optional>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// The handles of the parts whose owners ended leave first, so an owner that adds parts again and again keeps no handle of the parts that left.
HaylenHandle SnapshotsService::add(std::string_view name, SnapshotPartClient part, HaylenOwner owner) {
    std::vector<HaylenHandle> ended;
    // clang-format off
    parts.forEach([&ended](HaylenHandle handle, const Connection& connection) {
        if (!connection.isConnected()) {
            ended.push_back(handle);
        }
    });
    // clang-format on
    for (const HaylenHandle handle : ended) {
        parts.remove(handle);
    }

    Connection connection = snapshots.add(name, part, lifetimes.toLifetime(owner));
    return parts.add(std::move(connection));
}

void SnapshotsService::remove(HaylenHandle part) {
    std::optional<Connection> connection = parts.remove(part);
    if (!connection || !connection->isConnected()) {
        throw ContractError(HAYLEN_RESULT_STALE, "The part of the snapshots was removed, or its owner ended.");
    }

    connection->disconnect();
}

std::uint64_t SnapshotsService::save(std::uint64_t step) {
    return snapshots.save(step);
}

void SnapshotsService::restore(std::uint64_t step) {
    snapshots.restore(step);
}

void SnapshotsService::discard(std::uint64_t before) {
    snapshots.discard(before);
}

std::uint64_t SnapshotsService::getHash(std::uint64_t step) {
    return snapshots.getHash(step);
}

void SnapshotsService::getHashes(std::uint64_t step, HaylenSink hashes) {
    for (const Snapshots::PartHash& part : snapshots.getHashes(step)) {
        const HaylenCoreSnapshotsPartHash item = SnapshotsClient::PartHash::toC({.name = part.name, .hash = part.hash});
        hashes.write(hashes.user, &item);
    }
}

void SnapshotsService::setResimulating(bool value) {
    snapshots.setResimulating(value);
}

bool SnapshotsService::isResimulating() noexcept {
    return snapshots.isResimulating();
}

void SnapshotsService::setSimulating(bool value) noexcept {
    snapshots.setSimulating(value);
}

bool SnapshotsService::isSimulating() noexcept {
    return snapshots.isSimulating();
}

} // namespace haylen::core
