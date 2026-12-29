// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `1d5e7aa5e5ebf98763029c4609f97a7f05bd64837e7821ea3fa29572929b1c11`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::net {
// Why a call, a connection or a session of the network failed. The errors of the calls of a peer carry the same names as their code.
enum class FailureCode : std::uint32_t {
    Failed,
    Timeout,
    NotOpen,
    TooLarge,
    Busy,
    BadData,
    ServerFull,
    VersionMismatch,
    SessionExpired,
    ServerMismatch,
    TokenRequired,
    TokenInvalid,
    TokenExpired,
    TokenUsed,
    NotFound,
    LobbyFull,
    LobbyLocked,
    Removed,
    Cancelled,
    Refused,
    Offline,
    Unsupported,
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::FailureCode> : EnumTable<haylen::net::FailureCode> {
    static constexpr std::array<Entry, 22> kNames{{{"failed", Value::Failed}, {"timeout", Value::Timeout}, {"notOpen", Value::NotOpen}, {"tooLarge", Value::TooLarge}, {"busy", Value::Busy}, {"badData", Value::BadData}, {"serverFull", Value::ServerFull}, {"versionMismatch", Value::VersionMismatch}, {"sessionExpired", Value::SessionExpired}, {"serverMismatch", Value::ServerMismatch}, {"tokenRequired", Value::TokenRequired}, {"tokenInvalid", Value::TokenInvalid}, {"tokenExpired", Value::TokenExpired}, {"tokenUsed", Value::TokenUsed}, {"notFound", Value::NotFound}, {"lobbyFull", Value::LobbyFull}, {"lobbyLocked", Value::LobbyLocked}, {"removed", Value::Removed}, {"cancelled", Value::Cancelled}, {"refused", Value::Refused}, {"offline", Value::Offline}, {"unsupported", Value::Unsupported}}};
};

} // namespace haylen::core
