// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `fae958f12dea1f3d3a9f9b35a99f3e269cef2c7551c135803fd9707f191eec32`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/net/LobbyServerClient.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.LobbyServer`, whose object fills the table of the contract with the functions of the class.
class LobbyServerProvider {
  public:
    virtual ~LobbyServerProvider() = default;

    LobbyServerProvider(const LobbyServerProvider&) = delete;
    LobbyServerProvider& operator=(const LobbyServerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LobbyServerClient getClient() noexcept {
        return LobbyServerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LobbyServerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LobbyServerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void addPeer(PeerClient peer) = 0;
    [[nodiscard]] virtual LobbyServerClient::Stats getStats() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    LobbyServerProvider() = default;

  private:
    static HaylenResult addPeerEntry(void* self, HaylenObject peer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbyServerClient::kName, "addPeer", {}}, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractArguments::require(peer, LobbyServerClient::kName, "addPeer", "peer");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release<PeerClient>(peer);
            });
            static_cast<LobbyServerProvider*>(self)->addPeer(PeerClient(peer));
        });
        // clang-format on
    }

    static void getStatsEntry(void* self, HaylenNetLobbyServerStats* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LobbyServerClient::kName, "getStats", {}}, [&]() noexcept { *result = LobbyServerClient::Stats::toC(static_cast<LobbyServerProvider*>(self)->getStats()); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LobbyServerClient::kName, "release", {}}, [&]() noexcept { static_cast<LobbyServerProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNetLobbyServerTable& getTable() noexcept {
        static constexpr HaylenNetLobbyServerTable table{.addPeer = &LobbyServerProvider::addPeerEntry, .getStats = &LobbyServerProvider::getStatsEntry, .release = &LobbyServerProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::net
