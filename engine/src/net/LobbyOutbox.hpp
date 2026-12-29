#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

#include "haylen/net/Peer.hpp"
#include "net/RateLimit.hpp"

namespace haylen::net {

// What a player sends to its lobby server, in order. A reliable message waits here while the transport takes no more or while the player sent all that the server carries for it in a second, and an unreliable one that would have to wait is lost.
class LobbyOutbox final {
  public:
    // The most bytes that wait before the messages of the app are refused.
    static constexpr std::size_t kMaxWaitingBytes = 4194304;

    // Tells how many bytes the server carries for the player in a second, which it says as the player enters a lobby.
    void setRate(double bytesPerSecond, double now);

    // Sends a message that the server answers itself, which costs nothing of the rate.
    void sendRequest(std::span<const std::byte> bytes);

    // Sends a message that the server carries to another player.
    void sendCarried(Peer::Channel channel, std::span<const std::byte> bytes);

    // Whether the app may send another message.
    [[nodiscard]] bool hasRoom() const noexcept {
        return waitingBytes < kMaxWaitingBytes;
    }

    // Opens the way to the server, a player of the peer, with the greeting that goes before everything that waits.
    void open(Peer& value, std::uint32_t player, std::span<const std::byte> greeting);

    // Drops what waits once the connection ended. What comes after that waits until another one opens.
    void suspend() noexcept;

    // Nothing goes out any more.
    void close() noexcept;

    // Sends what waits as far as the transport and the rate take it.
    void flush(double now);

  private:
    struct Message {
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        double cost = 0.0;
        std::vector<std::byte> bytes;
    };

    void sendReliable(Peer::Channel channel, double cost, std::span<const std::byte> bytes);

    // Tells whether the message left, and takes its cost from the rate then.
    [[nodiscard]] bool write(Peer::Channel channel, double cost, std::span<const std::byte> bytes);

    Peer* peer = nullptr;
    std::uint32_t server = 0;
    bool closed = false;
    double time = 0.0;
    bool rated = false;
    RateLimit rate;
    std::deque<Message> waiting;
    std::size_t waitingBytes = 0;
};

} // namespace haylen::net
