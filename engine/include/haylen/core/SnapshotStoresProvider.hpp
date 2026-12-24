// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `1a0d854342e473b42ae5fbcc9cdecb6f4bc50bd1a09f2fc912b66b3908d84651`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/SnapshotStoresClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.SnapshotStores`, whose object fills the table of the contract with the functions of the class.
class SnapshotStoresProvider {
  public:
    virtual ~SnapshotStoresProvider() = default;

    SnapshotStoresProvider(const SnapshotStoresProvider&) = delete;
    SnapshotStoresProvider& operator=(const SnapshotStoresProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SnapshotStoresClient getClient() noexcept {
        return SnapshotStoresClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SnapshotStoresProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SnapshotStoresProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const SnapshotStoresClient::Options& options) = 0;
    virtual void release(HaylenHandle store) = 0;
    virtual HaylenHandle add(HaylenHandle store, std::string_view name, SnapshotPartClient part, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle store, HaylenHandle part) = 0;
    [[nodiscard]] virtual std::uint64_t save(HaylenHandle store, std::uint64_t step) = 0;
    virtual void restore(HaylenHandle store, std::uint64_t step) = 0;
    virtual void discard(HaylenHandle store, std::uint64_t before) = 0;
    [[nodiscard]] virtual std::uint64_t getHash(HaylenHandle store, std::uint64_t step) = 0;
    virtual void getHashes(HaylenHandle store, std::uint64_t step, HaylenSink hashes) = 0;

  protected:
    SnapshotStoresProvider() = default;

  private:
    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenCoreSnapshotStoresOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotStoresClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_SNAPSHOT_STORES_OPTIONS_TYPE, "haylen.core.SnapshotStores.Options"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<SnapshotStoresProvider*>(self)->getKnownChains(), SnapshotStoresClient::kName, "create");
            *result = static_cast<SnapshotStoresProvider*>(self)->create(owner, SnapshotStoresClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle store, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotStoresClient::kName, "release", {}}, [&] { static_cast<SnapshotStoresProvider*>(self)->release(store); });
    }

    static HaylenResult addEntry(void* self, HaylenHandle store, HaylenString name, HaylenObject part, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotStoresClient::kName, "add", {}}, [&] {
            core::ContractArguments::requireWhole<SnapshotPartClient>(part, SnapshotStoresClient::kName, "add", "part");
            *result = static_cast<SnapshotStoresProvider*>(self)->add(store, core::ContractValues::fromC(name), SnapshotPartClient(part), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle store, HaylenHandle part, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotStoresClient::kName, "remove", {}}, [&] { static_cast<SnapshotStoresProvider*>(self)->remove(store, part); });
    }

    static HaylenResult saveEntry(void* self, HaylenHandle store, uint64_t step, uint64_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotStoresClient::kName, "save", {}}, [&] { *result = static_cast<SnapshotStoresProvider*>(self)->save(store, step); });
    }

    static HaylenResult restoreEntry(void* self, HaylenHandle store, uint64_t step, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotStoresClient::kName, "restore", {}}, [&] { static_cast<SnapshotStoresProvider*>(self)->restore(store, step); });
    }

    static HaylenResult discardEntry(void* self, HaylenHandle store, uint64_t before, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotStoresClient::kName, "discard", {}}, [&] { static_cast<SnapshotStoresProvider*>(self)->discard(store, before); });
    }

    static HaylenResult getHashEntry(void* self, HaylenHandle store, uint64_t step, uint64_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotStoresClient::kName, "getHash", {}}, [&] { *result = static_cast<SnapshotStoresProvider*>(self)->getHash(store, step); });
    }

    static HaylenResult getHashesEntry(void* self, HaylenHandle store, uint64_t step, HaylenSink hashes, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotStoresClient::kName, "getHashes", {}}, [&] { static_cast<SnapshotStoresProvider*>(self)->getHashes(store, step, hashes); });
    }

    [[nodiscard]] static const HaylenCoreSnapshotStoresTable& getTable() noexcept {
        static constexpr HaylenCoreSnapshotStoresTable table{.create = &SnapshotStoresProvider::createEntry, .release = &SnapshotStoresProvider::releaseEntry, .add = &SnapshotStoresProvider::addEntry, .remove = &SnapshotStoresProvider::removeEntry, .save = &SnapshotStoresProvider::saveEntry, .restore = &SnapshotStoresProvider::restoreEntry, .discard = &SnapshotStoresProvider::discardEntry, .getHash = &SnapshotStoresProvider::getHashEntry, .getHashes = &SnapshotStoresProvider::getHashesEntry};
        return table;
    }
};

} // namespace haylen::core
