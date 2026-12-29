#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/WebSocket.hpp"
#include "net/PeerEvents.hpp"

namespace haylen::net {

// The peer of the client of a session over a `WebSocket`, which joins once the server sends its welcome with the IDs and keeps the socket alive until it is released.
class WebSocketPeer final : public PeerProvider {
  public:
    explicit WebSocketPeer(std::shared_ptr<WebSocket> owner) noexcept;

    [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override;
    [[nodiscard]] PeerClient::Role getRole() noexcept override;
    [[nodiscard]] std::uint64_t getMaxMessageSize(PeerClient::Channel channel) noexcept override;
    void send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) override;
    void receive(HaylenSink events) noexcept override;
    [[nodiscard]] PeerClient::Stats getStats(std::uint32_t player) override;
    void disconnect(std::uint32_t player) override;
    void release() noexcept override;

  private:
    friend class WebSocket;

    // How the sentences of a welcome that the peer refuses name it, after the sentence that names the server.
    static constexpr std::string_view kWelcome = "welcome of the server";

    // What the socket hands its peer: a connection that opened, every message, and the end of a connection, which is the last one or comes before the next attempt of a socket that reconnects.
    void hearOpen() noexcept;
    void hear(std::string_view message, bool binary);
    void hearEnd(bool last);

    // Reads the IDs and the largest message of the session, and throws `std::invalid_argument` with the sentence that says what is wrong with them.
    void readWelcome(std::string_view text);

    // Ends the connection of a server that broke the form of the messages.
    void refuse(std::string_view sentence);

    void checkServer(std::uint32_t player) const;

    std::shared_ptr<WebSocket> socket;
    PeerEvents events;
    std::vector<std::byte> packet;
    std::uint32_t localPlayer = 0;
    std::uint32_t serverPlayer = 0;
    std::uint64_t maxMessageSize = 0;
    std::uint64_t sentBytes = 0;
    std::uint64_t receivedBytes = 0;
    bool joined = false;

    // Whether the peer heard its server leave, after which nothing that still arrives reaches it until the next connection opens.
    bool left = false;
};

} // namespace haylen::net
