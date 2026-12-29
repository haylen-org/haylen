// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f792f95f04ede5608efe24edc429a5438de30b34ee399c132591147af477ae5a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/UserDataClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.UserData`, whose object fills the table of the contract with the functions of the class.
class UserDataProvider {
  public:
    virtual ~UserDataProvider() = default;

    UserDataProvider(const UserDataProvider&) = delete;
    UserDataProvider& operator=(const UserDataProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] UserDataClient getClient() noexcept {
        return UserDataClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static UserDataProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<UserDataProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] UserDataClient getInner() const noexcept {
        return UserDataClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getDirectory(std::string_view identifier) = 0;
    [[nodiscard]] virtual std::string_view getCacheDirectory(std::string_view identifier) = 0;
    virtual void persist() = 0;
    [[nodiscard]] virtual std::string_view getRefusal() = 0;

  protected:
    UserDataProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getDirectoryEntry(void* self, HaylenString identifier, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UserDataClient::kName, "getDirectory", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<UserDataProvider*>(self)->getDirectory(haylen::core::ContractValues::fromC(identifier))); });
    }

    static HaylenResult getCacheDirectoryEntry(void* self, HaylenString identifier, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UserDataClient::kName, "getCacheDirectory", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<UserDataProvider*>(self)->getCacheDirectory(haylen::core::ContractValues::fromC(identifier))); });
    }

    static HaylenResult persistEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<UserDataProvider*>(self)->persist(); });
    }

    static HaylenResult getRefusalEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UserDataClient::kName, "getRefusal", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<UserDataProvider*>(self)->getRefusal()); });
    }

    [[nodiscard]] static const HaylenPlatformUserDataTable& getTable() noexcept {
        static constexpr HaylenPlatformUserDataTable table{.getDirectory = &UserDataProvider::getDirectoryEntry, .getCacheDirectory = &UserDataProvider::getCacheDirectoryEntry, .persist = &UserDataProvider::persistEntry, .getRefusal = &UserDataProvider::getRefusalEntry};
        return table;
    }
};

} // namespace haylen::platform
