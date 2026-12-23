#include "net/LobbyMatchmaker.hpp"

#include "haylen/net/LobbyConnection.hpp"

namespace haylen::net {

LobbyMatchmaker::LobbyMatchmaker(LobbyConnection& owner) noexcept : connection(owner) {}

LobbyClient LobbyMatchmaker::hostLobby(HaylenCallback events, const MatchmakerClient::LobbyOptions& options) {
    return connection.hostLobby(events, options);
}

LobbyClient LobbyMatchmaker::joinLobby(std::string_view lobby, HaylenCallback events) {
    return connection.joinLobby(lobby, events);
}

void LobbyMatchmaker::findLobbies(const core::Variant& filter, HaylenCallback done) {
    connection.findLobbies(filter, done);
}

} // namespace haylen::net
