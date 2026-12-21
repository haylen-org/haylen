#include "haylen/net/MessageFraming.hpp"

#include <format>

namespace haylen::net {

MessageFraming::Error::Error(Problem value, std::uint64_t size, std::uint64_t maxMessageSize) : std::invalid_argument(describe(value, size, maxMessageSize)), problem(value) {}

std::string MessageFraming::Error::describe(Problem value, std::uint64_t size, std::uint64_t maxMessageSize) {
    if (value == Problem::Size) {
        return std::format("The connection carried a message of {} bytes, larger than the {} bytes that it takes.", size, maxMessageSize);
    }

    return "The connection carried a message that is damaged or was not made by this version of Haylen.";
}

void MessageFraming::StreamReader::append(std::span<const std::byte> data) {
    if (start > 0) {
        bytes.erase(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(start));
        start = 0;
    }

    bytes.insert(bytes.end(), data.begin(), data.end());
}

// The length ends at the first byte without its high bit, so its tenth byte holds the last bit of 64 and ends it. A length that needs more bits or claims more than the largest message fails before its bytes arrive.
bool MessageFraming::StreamReader::next(Message& message) {
    const std::span<const std::byte> waiting = std::span<const std::byte>(bytes).subspan(start);
    std::uint64_t length = 0;
    std::size_t lengthSize = 0;
    bool lengthEnded = false;
    while (!lengthEnded && lengthSize < waiting.size()) {
        const auto value = std::to_integer<std::uint64_t>(waiting[lengthSize]);
        const std::size_t shift = lengthSize * 7;
        if (lengthSize == kMaxLengthSize - 1 && value > 1) {
            throw Error(Error::Problem::Length, 0, maxMessageSize);
        }

        length |= (value & 0x7FU) << shift;
        lengthEnded = (value & 0x80U) == 0;
        ++lengthSize;
    }

    if (!lengthEnded) {
        return false;
    }

    if (length > maxMessageSize) {
        throw Error(Error::Problem::Size, length, maxMessageSize);
    }

    const std::size_t total = lengthSize + 1 + static_cast<std::size_t>(length);
    if (waiting.size() < total) {
        return false;
    }

    message.channel = readChannel(waiting[lengthSize], length, maxMessageSize);
    message.data = waiting.subspan(lengthSize + 1, static_cast<std::size_t>(length));
    start += total;
    return true;
}

void MessageFraming::writeStream(std::vector<std::byte>& output, Peer::Channel channel, std::span<const std::byte> data) {
    std::uint64_t length = data.size();
    do {
        const auto low = static_cast<std::uint8_t>(length & 0x7FU);
        length >>= 7;
        output.push_back(static_cast<std::byte>(length == 0 ? low : low | 0x80U));
    } while (length != 0);

    output.push_back(static_cast<std::byte>(channel));
    output.insert(output.end(), data.begin(), data.end());
}

void MessageFraming::writePacket(std::vector<std::byte>& output, Peer::Channel channel, std::span<const std::byte> data) {
    output.push_back(static_cast<std::byte>(channel));
    output.insert(output.end(), data.begin(), data.end());
}

MessageFraming::Message MessageFraming::readPacket(std::span<const std::byte> packet, std::uint64_t maxMessageSize) {
    if (packet.empty()) {
        throw Error(Error::Problem::Channel, 0, maxMessageSize);
    }

    const std::uint64_t size = packet.size() - kPacketHeaderSize;
    if (size > maxMessageSize) {
        throw Error(Error::Problem::Size, size, maxMessageSize);
    }

    return Message{.channel = readChannel(packet.front(), size, maxMessageSize), .data = packet.subspan(kPacketHeaderSize)};
}

Peer::Channel MessageFraming::readChannel(std::byte value, std::uint64_t size, std::uint64_t maxMessageSize) {
    const auto channel = std::to_integer<std::uint32_t>(value);
    if (channel > static_cast<std::uint32_t>(Peer::Channel::Unreliable)) {
        throw Error(Error::Problem::Channel, size, maxMessageSize);
    }

    return static_cast<Peer::Channel>(channel);
}

} // namespace haylen::net
