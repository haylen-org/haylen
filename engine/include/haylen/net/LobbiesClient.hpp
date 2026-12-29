// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `14527451d6bc03849c8a7bfb559d07db79751558ca33e35e78cb9e435a77c654`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/LobbyConnectionClient.hpp"
#include "haylen/net/LobbyServerClient.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/SessionsClient.hpp"

namespace haylen::net {

// The client of the service `haylen.net.Lobbies`, which calls the table of its provider. The lobbies that a game serves itself: the connection of a player to the lobby server of the engine, and that server. The lobbies of a connection answer in `Matchmakers` and `Transports` under its name, as those of a store do.
class LobbiesClient final {
  public:
    // How a player meets the others of the server.
    struct ConnectOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_LOBBIES_CONNECT_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Lobbies.ConnectOptions";

        std::string_view playerName{};
        bool relayedOnly{};
        std::span<const HaylenNetSessionsIceServer> iceServers{};
        bool localAddresses{};
        double connectTimeout{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetLobbiesConnectOptions toC(const ConnectOptions& value) noexcept {
            HaylenNetLobbiesConnectOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.playerName = haylen::core::ContractValues::toC(value.playerName);
            result.relayedOnly = value.relayedOnly;
            result.iceServers = value.iceServers.data();
            result.iceServersCount = value.iceServers.size();
            result.localAddresses = value.localAddresses;
            result.connectTimeout = value.connectTimeout;
            return result;
        }
        [[nodiscard]] static ConnectOptions fromC(const HaylenNetLobbiesConnectOptions& value) noexcept {
            ConnectOptions result;
            result.playerName = haylen::core::ContractValues::fromC(value.playerName);
            result.relayedOnly = value.relayedOnly;
            result.iceServers = value.iceServersCount == 0 ? std::span<const HaylenNetSessionsIceServer>() : std::span<const HaylenNetSessionsIceServer>(value.iceServers, value.iceServersCount);
            result.localAddresses = value.localAddresses;
            result.connectTimeout = value.connectTimeout;
            result.next = value.header.next;
            return result;
        }
    };

    // What a server takes. A field of 0 takes the default that it names.
    struct ServerOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_LOBBIES_SERVER_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Lobbies.ServerOptions";

        std::uint32_t maxLobbies{};
        std::uint32_t maxMembers{};
        std::uint32_t maxLobbiesPerPlayer{};
        double maxRequestsPerSecond{};
        double maxBytesPerSecond{};
        double maxFailedJoinsPerMinute{};
        double maxAddressFailedJoinsPerMinute{};
        double greetingTimeout{};
        double resumeWindow{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetLobbiesServerOptions toC(const ServerOptions& value) noexcept {
            HaylenNetLobbiesServerOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.maxLobbies = value.maxLobbies;
            result.maxMembers = value.maxMembers;
            result.maxLobbiesPerPlayer = value.maxLobbiesPerPlayer;
            result.maxRequestsPerSecond = value.maxRequestsPerSecond;
            result.maxBytesPerSecond = value.maxBytesPerSecond;
            result.maxFailedJoinsPerMinute = value.maxFailedJoinsPerMinute;
            result.maxAddressFailedJoinsPerMinute = value.maxAddressFailedJoinsPerMinute;
            result.greetingTimeout = value.greetingTimeout;
            result.resumeWindow = value.resumeWindow;
            return result;
        }
        [[nodiscard]] static ServerOptions fromC(const HaylenNetLobbiesServerOptions& value) noexcept {
            ServerOptions result;
            result.maxLobbies = value.maxLobbies;
            result.maxMembers = value.maxMembers;
            result.maxLobbiesPerPlayer = value.maxLobbiesPerPlayer;
            result.maxRequestsPerSecond = value.maxRequestsPerSecond;
            result.maxBytesPerSecond = value.maxBytesPerSecond;
            result.maxFailedJoinsPerMinute = value.maxFailedJoinsPerMinute;
            result.maxAddressFailedJoinsPerMinute = value.maxAddressFailedJoinsPerMinute;
            result.greetingTimeout = value.greetingTimeout;
            result.resumeWindow = value.resumeWindow;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.Lobbies";

    LobbiesClient() = default;
    explicit LobbiesClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetLobbiesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] LobbyConnectionClient connect(std::string_view name, PeerClient peer, const LobbiesClient::ConnectOptions& options) const {
        const HaylenNetLobbiesConnectOptions optionsValue = LobbiesClient::ConnectOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->connect(self, haylen::core::ContractValues::toC(name), peer.getObject(), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "connect");
        failure.requireWhole<LobbyConnectionClient>(result, kName, "connect");
        return LobbyConnectionClient(result);
    }

    [[nodiscard]] LobbyServerClient openServer(const LobbiesClient::ServerOptions& options) const {
        const HaylenNetLobbiesServerOptions optionsValue = LobbiesClient::ServerOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openServer(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openServer");
        failure.requireWhole<LobbyServerClient>(result, kName, "openServer");
        return LobbyServerClient(result);
    }

  private:
    const HaylenNetLobbiesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
