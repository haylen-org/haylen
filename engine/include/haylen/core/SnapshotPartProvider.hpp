// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `1d2e4582f4678764d08abbf12226402839a000ff6adda2b0b4b462e48c94ff48`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/SnapshotPartClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.SnapshotPart`, whose object fills the table of the contract with the functions of the class.
class SnapshotPartProvider {
  public:
    virtual ~SnapshotPartProvider() = default;

    SnapshotPartProvider(const SnapshotPartProvider&) = delete;
    SnapshotPartProvider& operator=(const SnapshotPartProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SnapshotPartClient getClient() noexcept {
        return SnapshotPartClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SnapshotPartProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SnapshotPartProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t save(std::uint64_t step) = 0;
    virtual void restore(std::uint64_t step) = 0;
    virtual void discard(std::uint64_t before) noexcept = 0;

  protected:
    SnapshotPartProvider() = default;

  private:
    static HaylenResult saveEntry(void* self, uint64_t step, uint64_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotPartClient::kName, "save", {}}, [&] { *result = static_cast<SnapshotPartProvider*>(self)->save(step); });
    }

    static HaylenResult restoreEntry(void* self, uint64_t step, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SnapshotPartClient::kName, "restore", {}}, [&] { static_cast<SnapshotPartProvider*>(self)->restore(step); });
    }

    static void discardEntry(void* self, uint64_t before) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, SnapshotPartClient::kName, "discard", {}}, [&]() noexcept { static_cast<SnapshotPartProvider*>(self)->discard(before); });
    }

    [[nodiscard]] static const HaylenCoreSnapshotPartTable& getTable() noexcept {
        static constexpr HaylenCoreSnapshotPartTable table{.save = &SnapshotPartProvider::saveEntry, .restore = &SnapshotPartProvider::restoreEntry, .discard = &SnapshotPartProvider::discardEntry};
        return table;
    }
};

} // namespace haylen::core
