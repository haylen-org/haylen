#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::net {

// Why a call, a connection or a session of the network failed: the code that apps compare and the sentence for people.
struct Failure {
    enum class Code : std::uint8_t {
        // Any reason without a code of its own, such as an address that nothing answers at.
        Failed,
        // The other side did not answer in time.
        Timeout,
        // The connection, the session, the stream or the peer is not open, since it still connects or since it ended.
        NotOpen,
        // The bytes are more than one message or one datagram carries.
        TooLarge,
        // The other side takes nothing more until it caught up.
        Busy,
        // The other side sent bytes that break the form of its protocol.
        BadData,
        // The server holds as many players as it takes.
        ServerFull,
        // The server speaks another version of the protocol of sessions.
        VersionMismatch,
        // The time to join again as the same player ran out.
        SessionExpired,
        // The server is not the one that the key of the session names.
        ServerMismatch,
        // The server takes only players with a connect token.
        TokenRequired,
        // The connect token carries another signature or names another server.
        TokenInvalid,
        // The connect token expired.
        TokenExpired,
        // A player joined with the connect token before.
        TokenUsed,
    };

    Code code = Code::Failed;
    std::string_view message{};

    // The error that a call throws, which carries the name of the code, across the plugin contract too.
    [[nodiscard]] static core::ContractError makeError(Code code, const std::string& message);
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::Failure::Code> : EnumTable<haylen::net::Failure::Code> {
    static constexpr std::array<Entry, 14> kNames{{
        {"failed", Value::Failed},
        {"timeout", Value::Timeout},
        {"notOpen", Value::NotOpen},
        {"tooLarge", Value::TooLarge},
        {"busy", Value::Busy},
        {"badData", Value::BadData},
        {"serverFull", Value::ServerFull},
        {"versionMismatch", Value::VersionMismatch},
        {"sessionExpired", Value::SessionExpired},
        {"serverMismatch", Value::ServerMismatch},
        {"tokenRequired", Value::TokenRequired},
        {"tokenInvalid", Value::TokenInvalid},
        {"tokenExpired", Value::TokenExpired},
        {"tokenUsed", Value::TokenUsed},
    }};
};

} // namespace haylen::core
