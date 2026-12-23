#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/net/ConnectToken.hpp"
#include "net/HostLimits.hpp"
#include "net/UdpProtocol.hpp"

namespace haylen::net {

// What the server of a UDP session checks in a hello before it spends work or memory on it. A cookie, a keyed hash of the address and the ephemeral key of the client under a secret of the server, proves that the client receives at its address, so the server keeps nothing of a hello without one and answers it with a smaller packet. The handshakes of each address that proved it are counted against a rate, and a connect token must carry the signature of the backend, name this server, not have expired and not have joined before.
class UdpGate final {
  public:
    struct Options {
        std::optional<ConnectToken::Key> tokenKey;
        std::string serverName;
        double maxHandshakesPerSecond = 10.0;
    };

    // The seconds that a cookie holds, which the gate takes in its window and the window after it.
    static constexpr double kCookieLife = 10.0;

    explicit UdpGate(Options settings);

    [[nodiscard]] UdpProtocol::Cookie makeCookie(const UdpProtocol::Key& ephemeral, std::string_view host, int port, double now) const noexcept;
    [[nodiscard]] bool hasCookie(const UdpProtocol::Hello& hello, std::string_view host, int port, double now) const noexcept;

    // Count a handshake or a STUN request of the address and answer whether its rate leaves room for it. Anyone writes the address of another machine on a request, so the requests count apart and never take the room of a handshake.
    [[nodiscard]] bool takeHandshake(std::string_view host, double now);
    [[nodiscard]] bool takeStunRequest(std::string_view host, double now);

    [[nodiscard]] bool checksTokens() const noexcept {
        return options.tokenKey.has_value();
    }

    // Checks a connect token against the key of the backend, the name of the server and the time of the system, without marking it as used, and answers the reason to refuse it.
    [[nodiscard]] std::optional<UdpProtocol::Refusal> checkToken(std::span<const std::byte> token, ConnectToken::Claims& claims);

    // Marks the token as used until it expires.
    void useToken(const ConnectToken::Claims& claims);

  private:
    [[nodiscard]] static bool take(HostLimits& limits, std::string_view host, double now);
    [[nodiscard]] static std::int64_t getUnixTime() noexcept;

    Options options;
    UdpProtocol::Key cookieSecret{};
    HostLimits handshakes;
    HostLimits stunRequests;
    std::map<std::array<std::uint8_t, ConnectToken::kNonceSize>, std::int64_t> usedTokens;
};

} // namespace haylen::net
