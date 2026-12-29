// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `9c9d55bc939f0a20a24f27a6ff1e6ce1178b580c8bb9923467dffd2b2a5140fc`.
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
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::FailureCode> : EnumTable<haylen::net::FailureCode> {
    static constexpr std::array<Entry, 18> kNames{{{"failed", Value::Failed}, {"timeout", Value::Timeout}, {"notOpen", Value::NotOpen}, {"tooLarge", Value::TooLarge}, {"busy", Value::Busy}, {"badData", Value::BadData}, {"serverFull", Value::ServerFull}, {"versionMismatch", Value::VersionMismatch}, {"sessionExpired", Value::SessionExpired}, {"serverMismatch", Value::ServerMismatch}, {"tokenRequired", Value::TokenRequired}, {"tokenInvalid", Value::TokenInvalid}, {"tokenExpired", Value::TokenExpired}, {"tokenUsed", Value::TokenUsed}, {"notFound", Value::NotFound}, {"lobbyFull", Value::LobbyFull}, {"lobbyLocked", Value::LobbyLocked}, {"removed", Value::Removed}}};
};

} // namespace haylen::core
