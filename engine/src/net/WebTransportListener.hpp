#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/net/Peer.hpp"
#include "haylen/net/WebTransportServer.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

// The UDP socket and the QUIC connections of a `WebTransportServer`, which the build takes from QUIC where it has QUIC and from `unavailable` elsewhere. Each connection carries the ID of its player once its session opened, and every call of the listener into its server comes while the server pumps it.
class WebTransportListener final {
  public:
    // Binds the port in the background. Throws `core::ContractError` with `unsupported` on a platform without QUIC and `std::runtime_error` with the reason when the certificate does not load.
    WebTransportListener(core::JobSystem& jobs, const WebTransportServer::Options& options, WebTransportServer& owner);

    // Closes every session, sends the closes and stops listening, so no call reaches the server after.
    ~WebTransportListener();

    WebTransportListener(const WebTransportListener&) = delete;
    WebTransportListener& operator=(const WebTransportListener&) = delete;

    [[nodiscard]] int getPort() const noexcept;
    [[nodiscard]] std::string getCertificateHash() const;

    // Reads the datagrams that arrived, which tell the server what reached its players, and sends what the connections hold.
    void pump();
    void flush();

    // Writes the bytes of a channel to the session of the player: the reliable channels on its streams and the unreliable one in a datagram.
    void write(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data);

    // The bytes of the messages on the reliable channels that wait for the client to take them.
    [[nodiscard]] std::uint64_t getWaitingBytes(std::uint32_t player) const noexcept;

    // Ends the session of the player with the reason, and nothing of it reaches the server after.
    void close(std::uint32_t player, std::string_view reason);

    [[nodiscard]] double getRoundTrip(std::uint32_t player) const noexcept;
    [[nodiscard]] float getLoss(std::uint32_t player) const noexcept;

    // Lets go of the socket at once, without sending the closes.
    void detach() noexcept;

  private:
    struct Connections;

    [[nodiscard]] static double getSteadySeconds();

    std::unique_ptr<Connections> connections;
};

} // namespace haylen::net
