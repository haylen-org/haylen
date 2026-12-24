// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `f5c746811f63bde3a0cb4af9f50fe3f3cb6b4b0004358d163a8c1e13954d3597`.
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
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::FailureCode> : EnumTable<haylen::net::FailureCode> {
    static constexpr std::array<Entry, 14> kNames{{{"failed", Value::Failed}, {"timeout", Value::Timeout}, {"notOpen", Value::NotOpen}, {"tooLarge", Value::TooLarge}, {"busy", Value::Busy}, {"badData", Value::BadData}, {"serverFull", Value::ServerFull}, {"versionMismatch", Value::VersionMismatch}, {"sessionExpired", Value::SessionExpired}, {"serverMismatch", Value::ServerMismatch}, {"tokenRequired", Value::TokenRequired}, {"tokenInvalid", Value::TokenInvalid}, {"tokenExpired", Value::TokenExpired}, {"tokenUsed", Value::TokenUsed}}};
};

} // namespace haylen::core
