// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `3c0e2178fa88f5ce00be427f5a4eeb1e16c48db80cfeb27c38a69d68a3d755ec`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/LobbiesClient.hpp"
#include "haylen/net/LobbyConnectionClient.hpp"
#include "haylen/net/LobbyServerClient.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Lobbies`, whose object fills the table of the contract with the functions of the class.
class LobbiesProvider {
  public:
    virtual ~LobbiesProvider() = default;

    LobbiesProvider(const LobbiesProvider&) = delete;
    LobbiesProvider& operator=(const LobbiesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LobbiesClient getClient() noexcept {
        return LobbiesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LobbiesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LobbiesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual LobbyConnectionClient connect(std::string_view name, PeerClient peer, const LobbiesClient::ConnectOptions& options) = 0;
    [[nodiscard]] virtual LobbyServerClient openServer(const LobbiesClient::ServerOptions& options) = 0;

  protected:
    LobbiesProvider() = default;

  private:
    static HaylenResult connectEntry(void* self, HaylenString name, HaylenObject peer, const HaylenNetLobbiesConnectOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbiesClient::kName, "connect", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_LOBBIES_CONNECT_OPTIONS_TYPE, "haylen.net.Lobbies.ConnectOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<LobbiesProvider*>(self)->getKnownChains(), LobbiesClient::kName, "connect");
            *result = static_cast<LobbiesProvider*>(self)->connect(haylen::core::ContractValues::fromC(name), PeerClient(peer), LobbiesClient::ConnectOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult openServerEntry(void* self, const HaylenNetLobbiesServerOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbiesClient::kName, "openServer", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_LOBBIES_SERVER_OPTIONS_TYPE, "haylen.net.Lobbies.ServerOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<LobbiesProvider*>(self)->getKnownChains(), LobbiesClient::kName, "openServer");
            *result = static_cast<LobbiesProvider*>(self)->openServer(LobbiesClient::ServerOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenNetLobbiesTable& getTable() noexcept {
        static constexpr HaylenNetLobbiesTable table{.connect = &LobbiesProvider::connectEntry, .openServer = &LobbiesProvider::openServerEntry};
        return table;
    }
};

} // namespace haylen::net
