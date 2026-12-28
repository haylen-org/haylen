// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `67a4bf4696b19d6b07fb83bc86bb0b2f3d0516f5da4937dfd90832717249c7aa`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SnapshotPartClient.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Snapshots`, which calls the table of its provider. The parts of the state of a simulation, which a network model, a replay or a tool saves at every step, takes back to a step it saved and compares between machines by the hash of each part. The engine plays no step itself: whoever runs the simulation names the steps. While it plays steps again after a restore, it marks the snapshots as resimulating, so the effects that cannot be taken back, such as sounds, do not repeat.
class SnapshotsClient final {
  public:
    // The hash of one part in a step.
    struct PartHash {
        static constexpr std::uint64_t kType = HAYLEN_CORE_SNAPSHOTS_PART_HASH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Snapshots.PartHash";

        std::string_view name{};
        std::uint64_t hash{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreSnapshotsPartHash toC(const PartHash& value) noexcept {
            HaylenCoreSnapshotsPartHash result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = core::ContractValues::toC(value.name);
            result.hash = value.hash;
            return result;
        }
        [[nodiscard]] static PartHash fromC(const HaylenCoreSnapshotsPartHash& value) noexcept {
            PartHash result;
            result.name = core::ContractValues::fromC(value.name);
            result.hash = value.hash;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Snapshots";

    SnapshotsClient() = default;
    explicit SnapshotsClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreSnapshotsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, SnapshotPartClient part, HaylenOwner owner) const {
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, core::ContractValues::toC(name), part.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle part) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, part, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] std::uint64_t save(std::uint64_t step) const {
        uint64_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->save(self, step, &result, failure.getError());
        failure.check(code, kName, "save");
        return result;
    }

    void restore(std::uint64_t step) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->restore(self, step, failure.getError());
        failure.check(code, kName, "restore");
    }

    void discard(std::uint64_t before) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->discard(self, before, failure.getError());
        failure.check(code, kName, "discard");
    }

    [[nodiscard]] std::uint64_t getHash(std::uint64_t step) const {
        uint64_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getHash(self, step, &result, failure.getError());
        failure.check(code, kName, "getHash");
        return result;
    }

    void getHashes(std::uint64_t step, HaylenSink hashes) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getHashes(self, step, hashes, failure.getError());
        failure.check(code, kName, "getHashes");
    }

    void setResimulating(bool value) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setResimulating(self, value, failure.getError());
        failure.check(code, kName, "setResimulating");
    }

    [[nodiscard]] bool isResimulating() const noexcept {
        return table->isResimulating(self);
    }

    void setSimulating(bool value) const noexcept {
        table->setSimulating(self, value);
    }

    [[nodiscard]] bool isSimulating() const noexcept {
        return table->isSimulating(self);
    }

  private:
    const HaylenCoreSnapshotsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
