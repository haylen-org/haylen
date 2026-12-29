#pragma once

#include <string_view>

#include "haylen/net/MatchmakerProvider.hpp"

namespace haylen::net {

class LobbyConnection;

// The matchmaker of a `LobbyConnection`, which forwards every call to the connection that holds it.
class LobbyMatchmaker final : public MatchmakerProvider {
  public:
    explicit LobbyMatchmaker(LobbyConnection& owner) noexcept;

    [[nodiscard]] LobbyClient hostLobby(HaylenCallback events, const MatchmakerClient::LobbyOptions& options) override;
    [[nodiscard]] LobbyClient joinLobby(std::string_view lobby, HaylenCallback events, const MatchmakerClient::JoinOptions& options) override;
    [[nodiscard]] LobbyClient joinOrHostLobby(const core::Variant& filter, HaylenCallback events, const MatchmakerClient::LobbyOptions& options) override;
    void findLobbies(const MatchmakerClient::SearchOptions& options, HaylenCallback done) override;

  private:
    LobbyConnection& connection;
};

} // namespace haylen::net
