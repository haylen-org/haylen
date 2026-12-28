// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `1bed36ccde5a45d2b1ab60885fcf7565899e9802bdb937900b5ef479802f4c77`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SnapshotPartClient.hpp"

namespace haylen::core {

// The client of the service `haylen.core.SnapshotStores`, which calls the table of its provider. The snapshots of further simulations of an app, each apart from those of `Snapshots`, which hold the one simulation of an ordinary game. A plugin that runs a second one, such as a match whose players all play in one app or a bot that tries its moves ahead, makes a store for it. The marks of `Snapshots` tell the engine about the steps of every simulation.
class SnapshotStoresClient final {
  public:
    // How a store is made.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_CORE_SNAPSHOT_STORES_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.SnapshotStores.Options";

        std::uint32_t capacity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreSnapshotStoresOptions toC(const Options& value) noexcept {
            HaylenCoreSnapshotStoresOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.capacity = value.capacity;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenCoreSnapshotStoresOptions& value) noexcept {
            Options result;
            result.capacity = value.capacity;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.SnapshotStores";

    SnapshotStoresClient() = default;
    explicit SnapshotStoresClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreSnapshotStoresTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const SnapshotStoresClient::Options& options) const {
        const HaylenCoreSnapshotStoresOptions optionsValue = SnapshotStoresClient::Options::toC(options);
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle store) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, store, failure.getError());
        failure.check(code, kName, "release");
    }

    HaylenHandle add(HaylenHandle store, std::string_view name, SnapshotPartClient part, HaylenOwner owner) const {
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, store, core::ContractValues::toC(name), part.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle store, HaylenHandle part) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, store, part, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] std::uint64_t save(HaylenHandle store, std::uint64_t step) const {
        uint64_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->save(self, store, step, &result, failure.getError());
        failure.check(code, kName, "save");
        return result;
    }

    void restore(HaylenHandle store, std::uint64_t step) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->restore(self, store, step, failure.getError());
        failure.check(code, kName, "restore");
    }

    void discard(HaylenHandle store, std::uint64_t before) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->discard(self, store, before, failure.getError());
        failure.check(code, kName, "discard");
    }

    [[nodiscard]] std::uint64_t getHash(HaylenHandle store, std::uint64_t step) const {
        uint64_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getHash(self, store, step, &result, failure.getError());
        failure.check(code, kName, "getHash");
        return result;
    }

    void getHashes(HaylenHandle store, std::uint64_t step, HaylenSink hashes) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getHashes(self, store, step, hashes, failure.getError());
        failure.check(code, kName, "getHashes");
    }

  private:
    const HaylenCoreSnapshotStoresTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
