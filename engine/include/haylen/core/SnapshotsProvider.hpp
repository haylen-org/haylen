// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `b7078857693d7d3415f74c05367154b41b8d7d3214d8cb166c9293fa05f57c63`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/SnapshotsClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Snapshots`, whose object fills the table of the contract with the functions of the class.
class SnapshotsProvider {
  public:
    virtual ~SnapshotsProvider() = default;

    SnapshotsProvider(const SnapshotsProvider&) = delete;
    SnapshotsProvider& operator=(const SnapshotsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SnapshotsClient getClient() noexcept {
        return SnapshotsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SnapshotsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SnapshotsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SnapshotsClient getInner() const noexcept {
        return SnapshotsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, SnapshotPartClient part, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle part) = 0;
    [[nodiscard]] virtual std::uint64_t save(std::uint64_t step) = 0;
    virtual void restore(std::uint64_t step) = 0;
    virtual void discard(std::uint64_t before) = 0;
    [[nodiscard]] virtual std::uint64_t getHash(std::uint64_t step) = 0;
    virtual void getHashes(std::uint64_t step, HaylenSink hashes) = 0;
    virtual void setResimulating(bool value) = 0;
    [[nodiscard]] virtual bool isResimulating() noexcept = 0;
    virtual void setSimulating(bool value) noexcept = 0;
    [[nodiscard]] virtual bool isSimulating() noexcept = 0;

  protected:
    SnapshotsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject part, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "add", {}}, [&] {
            core::ContractArguments::requireWhole<SnapshotPartClient>(part, SnapshotsClient::kName, "add", "part");
            core::ContractArguments::requireOwner(owner, SnapshotsClient::kName, "add", "owner");
            *result = static_cast<SnapshotsProvider*>(self)->add(core::ContractValues::fromC(name), SnapshotPartClient(part), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle part, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "remove", {}}, [&] { static_cast<SnapshotsProvider*>(self)->remove(part); });
    }

    static HaylenResult saveEntry(void* self, uint64_t step, uint64_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "save", {}}, [&] { *result = static_cast<SnapshotsProvider*>(self)->save(step); });
    }

    static HaylenResult restoreEntry(void* self, uint64_t step, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "restore", {}}, [&] { static_cast<SnapshotsProvider*>(self)->restore(step); });
    }

    static HaylenResult discardEntry(void* self, uint64_t before, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "discard", {}}, [&] { static_cast<SnapshotsProvider*>(self)->discard(before); });
    }

    static HaylenResult getHashEntry(void* self, uint64_t step, uint64_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "getHash", {}}, [&] { *result = static_cast<SnapshotsProvider*>(self)->getHash(step); });
    }

    static HaylenResult getHashesEntry(void* self, uint64_t step, HaylenSink hashes, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "getHashes", {}}, [&] { static_cast<SnapshotsProvider*>(self)->getHashes(step, hashes); });
    }

    static HaylenResult setResimulatingEntry(void* self, bool value, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "setResimulating", {}}, [&] { static_cast<SnapshotsProvider*>(self)->setResimulating(value); });
    }

    static bool isResimulatingEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "isResimulating", {}}, [&]() noexcept { return static_cast<SnapshotsProvider*>(self)->isResimulating(); });
    }

    static void setSimulatingEntry(void* self, bool value) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "setSimulating", {}}, [&]() noexcept { static_cast<SnapshotsProvider*>(self)->setSimulating(value); });
    }

    static bool isSimulatingEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, SnapshotsClient::kName, "isSimulating", {}}, [&]() noexcept { return static_cast<SnapshotsProvider*>(self)->isSimulating(); });
    }

    [[nodiscard]] static const HaylenCoreSnapshotsTable& getTable() noexcept {
        static constexpr HaylenCoreSnapshotsTable table{.add = &SnapshotsProvider::addEntry, .remove = &SnapshotsProvider::removeEntry, .save = &SnapshotsProvider::saveEntry, .restore = &SnapshotsProvider::restoreEntry, .discard = &SnapshotsProvider::discardEntry, .getHash = &SnapshotsProvider::getHashEntry, .getHashes = &SnapshotsProvider::getHashesEntry, .setResimulating = &SnapshotsProvider::setResimulatingEntry, .isResimulating = &SnapshotsProvider::isResimulatingEntry, .setSimulating = &SnapshotsProvider::setSimulatingEntry, .isSimulating = &SnapshotsProvider::isSimulatingEntry};
        return table;
    }
};

} // namespace haylen::core
