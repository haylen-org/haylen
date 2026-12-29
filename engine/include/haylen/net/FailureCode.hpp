// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `33353668d723707c11ee7199118247e07252899d6389845a965b312ddb3edb74`.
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
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::FailureCode> : EnumTable<haylen::net::FailureCode> {
    static constexpr std::array<Entry, 16> kNames{{{"failed", Value::Failed}, {"timeout", Value::Timeout}, {"notOpen", Value::NotOpen}, {"tooLarge", Value::TooLarge}, {"busy", Value::Busy}, {"badData", Value::BadData}, {"serverFull", Value::ServerFull}, {"versionMismatch", Value::VersionMismatch}, {"sessionExpired", Value::SessionExpired}, {"serverMismatch", Value::ServerMismatch}, {"tokenRequired", Value::TokenRequired}, {"tokenInvalid", Value::TokenInvalid}, {"tokenExpired", Value::TokenExpired}, {"tokenUsed", Value::TokenUsed}, {"notFound", Value::NotFound}, {"lobbyFull", Value::LobbyFull}}};
};

} // namespace haylen::core
