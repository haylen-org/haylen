// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `40e3851387ec03ad32fe3aa54a8e6de082089976a572af14583c8f7d649a7928`.
#pragma once

#include <cstdint>
#include <span>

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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setData(const core::Variant& data) = 0;
    virtual void release() noexcept = 0;

  protected:
    LobbyProvider() = default;

  private:
    static HaylenResult setDataEntry(void* self, HaylenVariant data, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, LobbyClient::kName, "setData", {}}, [&] { static_cast<LobbyProvider*>(self)->setData(core::ContractValues::fromC(data)); });
    }

    static void releaseEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, LobbyClient::kName, "release", {}}, [&]() noexcept { static_cast<LobbyProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNetLobbyTable& getTable() noexcept {
        static constexpr HaylenNetLobbyTable table{.setData = &LobbyProvider::setDataEntry, .release = &LobbyProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::net
