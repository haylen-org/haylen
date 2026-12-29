#pragma once

#include <cstdint>

namespace haylen::net {

// Why a lobby server gives a player no place in a lobby, or takes one back.
enum class LobbyRefusal : std::uint8_t {
    // The server speaks another version of the protocol.
    Version,
    NotFound,
    Full,
    // The player is in the lobby already.
    Entered,
    // The lobby asks for more members than the server takes.
    TooManyMembers,
    // The player is in as many lobbies as the server gives it.
    TooManyLobbies,
    ServerFull,
    // The player sent more bytes than the server carries.
    TooMuchTraffic,
    // The player, or its address, named too many lobbies that do not exist.
    TooManyFailedJoins,
    // The players of the lobby have another version of the app.
    AppVersion,
    Locked,
    // The owner of the lobby took the player out.
    Removed,
};

} // namespace haylen::net
