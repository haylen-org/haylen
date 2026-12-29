#include "net/LobbyMatchmaker.hpp"

#include "haylen/net/LobbyConnection.hpp"

namespace haylen::net {

LobbyMatchmaker::LobbyMatchmaker(LobbyConnection& owner) noexcept : connection(owner) {}

LobbyClient LobbyMatchmaker::hostLobby(HaylenCallback events, const MatchmakerClient::LobbyOptions& options) {
    return connection.hostLobby(events, options);
}

LobbyClient LobbyMatchmaker::joinLobby(std::string_view lobby, HaylenCallback events, const MatchmakerClient::JoinOptions& options) {
    return connection.joinLobby(lobby, events, options);
}

LobbyClient LobbyMatchmaker::joinOrHostLobby(const core::Variant& filter, HaylenCallback events, const MatchmakerClient::LobbyOptions& options) {
    return connection.joinOrHostLobby(filter, events, options);
}

void LobbyMatchmaker::findLobbies(const MatchmakerClient::SearchOptions& options, HaylenCallback done) {
    connection.findLobbies(options, done);
}

} // namespace haylen::net
