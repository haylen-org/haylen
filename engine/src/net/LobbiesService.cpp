#include "net/LobbiesService.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

#include "haylen/net/Failure.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "haylen/net/LobbyConnectionProvider.hpp"
#include "haylen/net/LobbyServer.hpp"
#include "haylen/net/LobbyServerProvider.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/Peer.hpp"
#include "net/ContractArguments.hpp"

namespace haylen::net {

class LobbiesService::HeldConnection final : public LobbyConnectionProvider {
  public:
    HeldConnection(LobbiesService& owner, std::shared_ptr<LobbyConnection> value) noexcept : service(owner), connection(std::move(value)) {}

    [[nodiscard]] LobbyConnectionClient::State getState() noexcept override {
        return ContractArguments::toEnum<LobbyConnectionClient::State>(connection->getState());
    }
    [[nodiscard]] LobbyConnectionClient::Failure getFailure() noexcept override {
        const std::optional<Failure>& failure = connection->getFailure();
        return failure ? LobbyConnectionClient::Failure{.code = failure->code, .message = failure->message} : LobbyConnectionClient::Failure{};
    }

    // Releasing the object destroys it.
    void release() noexcept override {
        connection->close();
        service.release(*this);
    }

  private:
    LobbiesService& service;
    std::shared_ptr<LobbyConnection> connection;
};

class LobbiesService::HeldServer final : public LobbyServerProvider {
  public:
    HeldServer(LobbiesService& owner, std::shared_ptr<LobbyServer> value) noexcept : service(owner), server(std::move(value)) {}

    // The peer only carries the lobbies, so the watch of the network leaves it out of the connections of the players.
    void addPeer(PeerClient peer) override {
        Peer taken(peer);
        service.plugin.getPeerWatch().setCarrier(taken);
        ContractArguments::checked([&] { server->addPeer(std::move(taken)); });
    }
    [[nodiscard]] LobbyServerClient::Stats getStats() noexcept override {
        const LobbyServer::Stats stats = server->getStats();
        return {.players = stats.players, .lobbies = stats.lobbies, .members = stats.members, .relayedBytes = stats.relayedBytes};
    }

    // Releasing the object destroys it.
    void release() noexcept override {
        server->close();
        service.release(*this);
    }

  private:
    LobbiesService& service;
    std::shared_ptr<LobbyServer> server;
};

LobbiesService::LobbiesService(NetPlugin& owner) noexcept : plugin(owner) {}

LobbiesService::~LobbiesService() = default;

void LobbiesService::stop() noexcept {
    connections.clear();
    servers.clear();
}

LobbyConnectionClient LobbiesService::connect(std::string_view name, PeerClient peer, const LobbiesClient::ConnectOptions& options) {
    Peer taken(peer);
    LobbyConnection::Options settings{.playerName = std::string(options.playerName), .direct = !options.relayedOnly, .iceServers = ContractArguments::readIceServers(options.iceServers), .localAddresses = options.localAddresses};
    ContractArguments::set(settings.connectTimeout, options.connectTimeout);
    std::shared_ptr<LobbyConnection> connection = ContractArguments::checked([&] { return plugin.connectLobbies(name, std::move(taken), std::move(settings), {}); });
    connections.push_back(std::make_unique<HeldConnection>(*this, std::move(connection)));
    return connections.back()->getClient();
}

LobbyServerClient LobbiesService::openServer(const LobbiesClient::ServerOptions& options) {
    LobbyServer::Options settings;
    ContractArguments::set(settings.maxLobbies, options.maxLobbies);
    ContractArguments::set(settings.maxMembers, options.maxMembers);
    ContractArguments::set(settings.maxLobbiesPerPlayer, options.maxLobbiesPerPlayer);
    ContractArguments::set(settings.maxRequestsPerSecond, options.maxRequestsPerSecond);
    ContractArguments::set(settings.maxBytesPerSecond, options.maxBytesPerSecond);
    ContractArguments::set(settings.maxFailedJoinsPerMinute, options.maxFailedJoinsPerMinute);
    ContractArguments::set(settings.maxAddressFailedJoinsPerMinute, options.maxAddressFailedJoinsPerMinute);
    ContractArguments::set(settings.greetingTimeout, options.greetingTimeout);
    ContractArguments::set(settings.resumeWindow, options.resumeWindow);
    settings.resumeWindow = std::max(settings.resumeWindow, 0.0);
    std::shared_ptr<LobbyServer> server = ContractArguments::checked([&] { return plugin.createLobbyServer(settings); });
    servers.push_back(std::make_unique<HeldServer>(*this, std::move(server)));
    return servers.back()->getClient();
}

void LobbiesService::release(const HeldConnection& connection) noexcept {
    std::erase_if(connections, [&connection](const std::unique_ptr<HeldConnection>& held) { return held.get() == &connection; });
}

void LobbiesService::release(const HeldServer& server) noexcept {
    std::erase_if(servers, [&server](const std::unique_ptr<HeldServer>& held) { return held.get() == &server; });
}

} // namespace haylen::net
