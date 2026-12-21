// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `5f009820a1ae3c2aadab0fffe695311a060a6639e537fdf5531dbfd8db4268f7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/PreferencesClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.Preferences`, whose object fills the table of the contract with the functions of the class.
class PreferencesProvider {
  public:
    virtual ~PreferencesProvider() = default;

    PreferencesProvider(const PreferencesProvider&) = delete;
    PreferencesProvider& operator=(const PreferencesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PreferencesClient getClient() noexcept {
        return PreferencesClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view get(std::string_view key) = 0;
    virtual void set(std::string_view key, std::string_view value) = 0;
    [[nodiscard]] virtual bool remove(std::string_view key) = 0;

  protected:
    PreferencesProvider() = default;

  private:
    static HaylenResult getEntry(void* self, HaylenString key, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PreferencesClient::kName, "get", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<PreferencesProvider*>(self)->get(haylen::core::ContractValues::fromC(key))); });
    }

    static HaylenResult setEntry(void* self, HaylenString key, HaylenString value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PreferencesClient::kName, "set", {}}, [&] { static_cast<PreferencesProvider*>(self)->set(haylen::core::ContractValues::fromC(key), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult removeEntry(void* self, HaylenString key, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PreferencesClient::kName, "remove", {}}, [&] { *result = static_cast<PreferencesProvider*>(self)->remove(haylen::core::ContractValues::fromC(key)); });
    }

    [[nodiscard]] static const HaylenStoragePreferencesTable& getTable() noexcept {
        static constexpr HaylenStoragePreferencesTable table{.get = &PreferencesProvider::getEntry, .set = &PreferencesProvider::setEntry, .remove = &PreferencesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::storage
