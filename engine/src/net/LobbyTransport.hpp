#pragma once

#include "haylen/net/TransportProvider.hpp"

namespace haylen::net {

class LobbyConnection;

// The transport of a `LobbyConnection`, whose peers join the members of a lobby that the player entered.
class LobbyTransport final : public TransportProvider {
  public:
    explicit LobbyTransport(LobbyConnection& owner) noexcept;

    [[nodiscard]] PeerClient open(PeerClient::Role role, const core::Variant& options) override;

  private:
    LobbyConnection& connection;
};

} // namespace haylen::net
