// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `ce2403080230cf2624a794afbe6585e7dd0eb8d2eda9581a6c7de7ad18395a27`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/SettingsSectionClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.SettingsSection`, whose object fills the table of the contract with the functions of the class.
class SettingsSectionProvider {
  public:
    virtual ~SettingsSectionProvider() = default;

    SettingsSectionProvider(const SettingsSectionProvider&) = delete;
    SettingsSectionProvider& operator=(const SettingsSectionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SettingsSectionClient getClient() noexcept {
        return SettingsSectionClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view capture(std::string_view stored) = 0;
    virtual void apply(std::string_view stored) = 0;

  protected:
    SettingsSectionProvider() = default;

  private:
    static HaylenResult captureEntry(void* self, HaylenString stored, HaylenString* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SettingsSectionClient::kName, "capture", {}}, [&] { *result = core::ContractValues::toC(static_cast<SettingsSectionProvider*>(self)->capture(core::ContractValues::fromC(stored))); });
    }

    static HaylenResult applyEntry(void* self, HaylenString stored, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SettingsSectionClient::kName, "apply", {}}, [&] { static_cast<SettingsSectionProvider*>(self)->apply(core::ContractValues::fromC(stored)); });
    }

    [[nodiscard]] static const HaylenStorageSettingsSectionTable& getTable() noexcept {
        static constexpr HaylenStorageSettingsSectionTable table{.capture = &SettingsSectionProvider::captureEntry, .apply = &SettingsSectionProvider::applyEntry};
        return table;
    }
};

} // namespace haylen::storage
