#include "haylen/net/SignalledSession.hpp"

#include <format>
#include <stdexcept>

namespace haylen::net {

void SignalledSession::checkConnection(Peer::Role role, std::uint32_t localPlayer, std::uint32_t player, bool known, std::size_t others) {
    if (player == 0 || player == localPlayer) {
        throw std::invalid_argument(std::format("The player {} connects to other players with IDs above 0, never to the player {}.", localPlayer, player));
    }

    if (known) {
        throw std::invalid_argument(std::format("The player {} connects to the player {} already.", localPlayer, player));
    }

    if (role == Peer::Role::Client && others > 0) {
        throw std::invalid_argument(std::format("The client {} connects to its server alone, so it cannot connect to the player {}.", localPlayer, player));
    }
}

} // namespace haylen::net
