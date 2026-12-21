#include "net/UdpGate.hpp"

#include <chrono>
#include <cmath>
#include <utility>

#include "net/UdpHandshake.hpp"

namespace haylen::net {

UdpGate::UdpGate(Options settings) : options(std::move(settings)), cookieSecret(UdpHandshake::makeRandomKey()) {}

UdpProtocol::Cookie UdpGate::makeCookie(const UdpProtocol::Key& ephemeral, std::string_view host, int port, double now) const noexcept {
    const auto window = static_cast<std::uint64_t>(std::floor(now / kCookieLife));
    return UdpHandshake::makeCookie(cookieSecret, window, host, port, ephemeral);
}

bool UdpGate::hasCookie(const UdpProtocol::Hello& hello, std::string_view host, int port, double now) const noexcept {
    const bool current = UdpHandshake::isEqual(hello.cookie, makeCookie(hello.ephemeral, host, port, now));
    const bool previous = UdpHandshake::isEqual(hello.cookie, makeCookie(hello.ephemeral, host, port, now - kCookieLife));
    return current || previous;
}

// Addresses whose buckets refilled count nothing, so the gate forgets them once it counts as many addresses as it may.
bool UdpGate::takeHandshake(std::string_view host, double now) {
    auto found = handshakes.find(std::string(host));
    if (found == handshakes.end() && handshakes.size() >= kMaxHosts) {
        std::erase_if(handshakes, [now](auto& entry) { return entry.second.isFull(now); });
    }

    if (found == handshakes.end() && handshakes.size() >= kMaxHosts) {
        return false;
    }

    if (found == handshakes.end()) {
        found = handshakes.emplace(std::string(host), RateLimit(options.maxHandshakesPerSecond, now)).first;
    }

    if (!found->second.hasRoom(now)) {
        return false;
    }

    found->second.take();
    return true;
}

std::optional<UdpProtocol::Refusal> UdpGate::checkToken(std::span<const std::byte> token, ConnectToken::Claims& claims) {
    if (token.empty()) {
        return UdpProtocol::Refusal::NoToken;
    }

    std::optional<ConnectToken::Claims> verified = ConnectToken::verify(token, *options.tokenKey);
    if (!verified) {
        return UdpProtocol::Refusal::BadToken;
    }

    const std::int64_t time = getUnixTime();
    std::erase_if(usedTokens, [time](const auto& entry) { return entry.second < time; });
    if (verified->expiresAt < time) {
        return UdpProtocol::Refusal::ExpiredToken;
    }

    if (verified->server != options.serverName) {
        return UdpProtocol::Refusal::OtherServer;
    }

    if (usedTokens.contains(verified->nonce)) {
        return UdpProtocol::Refusal::UsedToken;
    }

    claims = std::move(*verified);
    return std::nullopt;
}

void UdpGate::useToken(const ConnectToken::Claims& claims) {
    usedTokens[claims.nonce] = claims.expiresAt;
}

std::int64_t UdpGate::getUnixTime() noexcept {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

} // namespace haylen::net
