#include "net/ContractArguments.hpp"

#include <algorithm>

#include "haylen/core/ContractValues.hpp"
#include "haylen/net/SessionsClient.hpp"

namespace haylen::net {

int ContractArguments::readPort(std::uint32_t port) {
    if (port > kMaxPort) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A port is a number from 0 to {}, and {} is not one.", kMaxPort, port));
    }

    return static_cast<int>(port);
}

ContractArguments::Key ContractArguments::readKey(std::span<const std::byte> bytes, std::string_view name) {
    Key key{};
    if (bytes.size() != key.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The key \"{}\" has {} bytes, and {} bytes are none.", name, key.size(), bytes.size()));
    }

    std::ranges::transform(bytes, key.begin(), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    return key;
}

std::vector<std::string> ContractArguments::readTexts(std::span<const HaylenString> texts) {
    std::vector<std::string> read;
    read.reserve(texts.size());
    for (const HaylenString& text : texts) {
        read.emplace_back(core::ContractValues::fromC(text));
    }

    return read;
}

std::vector<WebRtcSession::IceServer> ContractArguments::readIceServers(std::span<const HaylenNetSessionsIceServer> servers) {
    std::vector<WebRtcSession::IceServer> read;
    read.reserve(servers.size());
    for (const HaylenNetSessionsIceServer& item : servers) {
        const auto server = SessionsClient::IceServer::fromC(item);
        read.push_back({.urls = readTexts(server.urls), .username = std::string(server.username), .credential = std::string(server.credential)});
    }

    return read;
}

WebSocket::Reconnect ContractArguments::readReconnect(const SocketsClient::Reconnect& options) noexcept {
    WebSocket::Reconnect read{.enabled = options.enabled, .maxAttempts = options.maxAttempts};
    set(read.initialDelay, options.initialDelay);
    set(read.maxDelay, options.maxDelay);
    set(read.multiplier, options.multiplier);
    set(read.jitter, options.jitter);
    read.jitter = std::max(read.jitter, 0.0F);
    return read;
}

} // namespace haylen::net
