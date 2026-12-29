// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `ee217afee9bd88c4b5829d42f429cea1c7025f5ed1382592e05d1d7f86480c51`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SettingsSectionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SettingsSectionsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SettingsSectionsClient getInner() const noexcept {
        return SettingsSectionsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view key, SettingsSectionClient section, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle section) = 0;
    virtual void capture() = 0;
    virtual void apply() = 0;

  protected:
    SettingsSectionsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString key, HaylenObject section, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SettingsSectionsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<SettingsSectionClient>(section, SettingsSectionsClient::kName, "add", "section");
            haylen::core::ContractArguments::requireOwner(owner, SettingsSectionsClient::kName, "add", "owner");
            *result = static_cast<SettingsSectionsProvider*>(self)->add(haylen::core::ContractValues::fromC(key), SettingsSectionClient(section), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle section, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SettingsSectionsClient::kName, "remove", {}}, [&] { static_cast<SettingsSectionsProvider*>(self)->remove(section); });
    }

    static HaylenResult captureEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SettingsSectionsClient::kName, "capture", {}}, [&] { static_cast<SettingsSectionsProvider*>(self)->capture(); });
    }

    static HaylenResult applyEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SettingsSectionsClient::kName, "apply", {}}, [&] { static_cast<SettingsSectionsProvider*>(self)->apply(); });
    }

    [[nodiscard]] static const HaylenStorageSettingsSectionsTable& getTable() noexcept {
        static constexpr HaylenStorageSettingsSectionsTable table{.add = &SettingsSectionsProvider::addEntry, .remove = &SettingsSectionsProvider::removeEntry, .capture = &SettingsSectionsProvider::captureEntry, .apply = &SettingsSectionsProvider::applyEntry};
        return table;
    }
};

} // namespace haylen::storage
