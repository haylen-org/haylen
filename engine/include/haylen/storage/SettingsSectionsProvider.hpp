// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `8245e79ff6883329b33610364fad7998608b359bddfd3fa31e0a66673edb76f6`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/SettingsSectionClient.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.SettingsSections`, whose object fills the table of the contract with the functions of the class.
class SettingsSectionsProvider {
  public:
    virtual ~SettingsSectionsProvider() = default;

    SettingsSectionsProvider(const SettingsSectionsProvider&) = delete;
    SettingsSectionsProvider& operator=(const SettingsSectionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SettingsSectionsClient getClient() noexcept {
        return SettingsSectionsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view key, SettingsSectionClient section, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle section) = 0;
    virtual void capture() = 0;
    virtual void apply() = 0;

  protected:
    SettingsSectionsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString key, HaylenObject section, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SettingsSectionsClient::kName, "add", {}}, [&] { *result = static_cast<SettingsSectionsProvider*>(self)->add(core::ContractValues::fromC(key), SettingsSectionClient(section), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle section, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SettingsSectionsClient::kName, "remove", {}}, [&] { static_cast<SettingsSectionsProvider*>(self)->remove(section); });
    }

    static HaylenResult captureEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SettingsSectionsClient::kName, "capture", {}}, [&] { static_cast<SettingsSectionsProvider*>(self)->capture(); });
    }

    static HaylenResult applyEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, SettingsSectionsClient::kName, "apply", {}}, [&] { static_cast<SettingsSectionsProvider*>(self)->apply(); });
    }

    [[nodiscard]] static const HaylenStorageSettingsSectionsTable& getTable() noexcept {
        static constexpr HaylenStorageSettingsSectionsTable table{.add = &SettingsSectionsProvider::addEntry, .remove = &SettingsSectionsProvider::removeEntry, .capture = &SettingsSectionsProvider::captureEntry, .apply = &SettingsSectionsProvider::applyEntry};
        return table;
    }
};

} // namespace haylen::storage
