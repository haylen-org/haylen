#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/net/LobbiesClient.hpp"
#include "haylen/net/LobbiesProvider.hpp"
#include "haylen/net/LobbyConnectionClient.hpp"
#include "haylen/net/LobbyServerClient.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

class NetPlugin;

// The service `haylen.net.Lobbies`, through which plugins of every language connect to the lobby server of a game and open one, through the network plugin, as an app does.
class LobbiesService final : public LobbiesProvider {
  public:
    explicit LobbiesService(NetPlugin& owner) noexcept;
    ~LobbiesService() override;

    // Lets go of the connections and the servers that a plugin never released, which the stop of the network plugin needs.
    void stop() noexcept;

    [[nodiscard]] LobbyConnectionClient connect(std::string_view name, PeerClient peer, const LobbiesClient::ConnectOptions& options) override;
    [[nodiscard]] LobbyServerClient openServer(const LobbiesClient::ServerOptions& options) override;

  private:
    class HeldConnection;
    class HeldServer;

    void release(const HeldConnection& connection) noexcept;
    void release(const HeldServer& server) noexcept;

    NetPlugin& plugin;
    std::vector<std::unique_ptr<HeldConnection>> connections;
    std::vector<std::unique_ptr<HeldServer>> servers;
};

} // namespace haylen::net
