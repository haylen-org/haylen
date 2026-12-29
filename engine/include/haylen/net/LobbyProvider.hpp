// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `dfec7b8f24f33e9b6da9489c002157f29fc4f235c04571015c5961f79452db1f`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/LobbyClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Lobby`, whose object fills the table of the contract with the functions of the class.
class LobbyProvider {
  public:
    virtual ~LobbyProvider() = default;

    LobbyProvider(const LobbyProvider&) = delete;
    LobbyProvider& operator=(const LobbyProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LobbyClient getClient() noexcept {
        return LobbyClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LobbyProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LobbyProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setData(const haylen::core::Variant& data) = 0;
    virtual void setMemberData(const haylen::core::Variant& data) = 0;
    virtual void removeMember(std::string_view member) = 0;
    virtual void transferOwnership(std::string_view member) = 0;
    virtual void setLocked(bool locked) = 0;
    virtual void release() noexcept = 0;

  protected:
    LobbyProvider() = default;

  private:
    static HaylenResult setDataEntry(void* self, HaylenVariant data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbyClient::kName, "setData", {}}, [&] { static_cast<LobbyProvider*>(self)->setData(haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult setMemberDataEntry(void* self, HaylenVariant data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbyClient::kName, "setMemberData", {}}, [&] { static_cast<LobbyProvider*>(self)->setMemberData(haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult removeMemberEntry(void* self, HaylenString member, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbyClient::kName, "removeMember", {}}, [&] { static_cast<LobbyProvider*>(self)->removeMember(haylen::core::ContractValues::fromC(member)); });
    }

    static HaylenResult transferOwnershipEntry(void* self, HaylenString member, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbyClient::kName, "transferOwnership", {}}, [&] { static_cast<LobbyProvider*>(self)->transferOwnership(haylen::core::ContractValues::fromC(member)); });
    }

    static HaylenResult setLockedEntry(void* self, bool locked, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbyClient::kName, "setLocked", {}}, [&] { static_cast<LobbyProvider*>(self)->setLocked(locked); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LobbyClient::kName, "release", {}}, [&]() noexcept { static_cast<LobbyProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNetLobbyTable& getTable() noexcept {
        static constexpr HaylenNetLobbyTable table{.setData = &LobbyProvider::setDataEntry, .setMemberData = &LobbyProvider::setMemberDataEntry, .removeMember = &LobbyProvider::removeMemberEntry, .transferOwnership = &LobbyProvider::transferOwnershipEntry, .setLocked = &LobbyProvider::setLockedEntry, .release = &LobbyProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::net
