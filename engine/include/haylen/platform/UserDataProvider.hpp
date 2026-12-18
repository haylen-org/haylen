// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a1924ad183b7e7c0612d36e8bd3d824b98d3de75ebe5896dc29a3200ab6009b9`.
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getDirectory(std::string_view identifier) = 0;
    virtual void persist() = 0;
    [[nodiscard]] virtual std::string_view getRefusal() = 0;

  protected:
    UserDataProvider() = default;

  private:
    static HaylenResult getDirectoryEntry(void* self, HaylenString identifier, HaylenString* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, UserDataClient::kName, "getDirectory", {}}, [&] { *result = core::ContractValues::toC(static_cast<UserDataProvider*>(self)->getDirectory(core::ContractValues::fromC(identifier))); });
    }

    static HaylenResult persistEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<UserDataProvider*>(self)->persist(); });
    }

    static HaylenResult getRefusalEntry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, UserDataClient::kName, "getRefusal", {}}, [&] { *result = core::ContractValues::toC(static_cast<UserDataProvider*>(self)->getRefusal()); });
    }

    [[nodiscard]] static const HaylenPlatformUserDataTable& getTable() noexcept {
        static constexpr HaylenPlatformUserDataTable table{.getDirectory = &UserDataProvider::getDirectoryEntry, .persist = &UserDataProvider::persistEntry, .getRefusal = &UserDataProvider::getRefusalEntry};
        return table;
    }
};

} // namespace haylen::platform
