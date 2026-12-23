#include "net/LobbyTransport.hpp"

#include "haylen/net/LobbyConnection.hpp"

namespace haylen::net {

LobbyTransport::LobbyTransport(LobbyConnection& owner) noexcept : connection(owner) {}

PeerClient LobbyTransport::open(PeerClient::Role role, const core::Variant& options) {
    return connection.openPeer(role, options);
}

} // namespace haylen::net
