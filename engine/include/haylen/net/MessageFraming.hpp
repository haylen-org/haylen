#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/net/Peer.hpp"

namespace haylen::net {

// The one form in which the transports of the engine and of plugins carry the messages of a peer. On a stream, which carries bytes without bounds, a message is an unsigned LEB128 length of its bytes, a channel byte and its bytes. In a packet, which keeps the bounds of what was sent, such as a datagram or a WebSocket message, a message is a channel byte and its bytes. The channel byte is the value of `Peer::Channel`. Every reader treats its bytes as hostile.
class MessageFraming final {
  public:
    // Bytes that a reader refuses. The problem is a value for the code that checks it, and the connection that carried them closes.
    class Error final : public std::invalid_argument {
      public:
        enum class Problem : std::uint8_t {
            Length,
            Size,
            Channel,
        };

        Error(Problem value, std::uint64_t size, std::uint64_t maxMessageSize);

        [[nodiscard]] Problem getProblem() const noexcept {
            return problem;
        }

      private:
        [[nodiscard]] static std::string describe(Problem value, std::uint64_t size, std::uint64_t maxMessageSize);

        Problem problem;
    };

    // A message that a reader found, whose bytes stay valid until the reader changes.
    struct Message {
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        std::span<const std::byte> data;
    };

    // Finds the messages of a stream in the bytes that arrive in pieces of any size, and keeps its memory once it holds the largest message.
    class StreamReader final {
      public:
        explicit StreamReader(std::uint64_t value) noexcept : maxMessageSize(value) {}

        // Adds the bytes that arrived, which moves the bytes of the messages found before.
        void append(std::span<const std::byte> data);

        // Finds the next whole message and returns `false` while the stream holds none. Throws `Error` for a broken length, a message larger than the largest one and an unknown channel.
        [[nodiscard]] bool next(Message& message);

      private:
        std::vector<std::byte> bytes;
        std::size_t start = 0;
        std::uint64_t maxMessageSize = 0;
    };

    // The bytes that a packet holds besides its message.
    static constexpr std::size_t kPacketHeaderSize = 1;

    // The most bytes of the length of a message on a stream, which holds 64 bits.
    static constexpr std::size_t kMaxLengthSize = 10;

    static void writeStream(std::vector<std::byte>& output, Peer::Channel channel, std::span<const std::byte> data);
    static void writePacket(std::vector<std::byte>& output, Peer::Channel channel, std::span<const std::byte> data);

    // Throws `Error` for a packet without a channel byte, an unknown channel and a message larger than the largest one.
    [[nodiscard]] static Message readPacket(std::span<const std::byte> packet, std::uint64_t maxMessageSize);

  private:
    [[nodiscard]] static Peer::Channel readChannel(std::byte value, std::uint64_t size, std::uint64_t maxMessageSize);
};

} // namespace haylen::net
