#include "haylen/core/ByteReader.hpp"

#include <format>
#include <stdexcept>

namespace haylen::core {

std::uint64_t ByteReader::readVarint() {
    std::uint64_t value = 0;
    for (std::size_t index = 0; index < kMaxVarintBytes; ++index) {
        if (position + index >= bytes.size()) {
            throw std::invalid_argument(std::format("The message ends inside the integer of variable length at byte {}.", position));
        }

        const auto byte = static_cast<std::uint64_t>(bytes[position + index]);
        const bool overflows = index == kMaxVarintBytes - 1 && byte > 1U;
        if (overflows) {
            break;
        }

        value |= (byte & 0x7FU) << (7U * index);
        if ((byte & 0x80U) == 0) {
            position += index + 1;
            return value;
        }
    }

    throw std::invalid_argument(std::format("The integer of variable length at byte {} holds more than 64 bits.", position));
}

std::int64_t ByteReader::readSignedVarint() {
    const std::uint64_t bits = readVarint();
    return static_cast<std::int64_t>((bits >> 1U) ^ (~(bits & 1U) + 1U));
}

void ByteReader::setPosition(std::size_t value) {
    if (value > bytes.size()) {
        throw std::invalid_argument(std::format("The position {} lies past the end of the message of {} bytes.", value, bytes.size()));
    }

    position = value;
}

std::span<const std::byte> ByteReader::take(std::size_t count) {
    if (count > getRemaining()) {
        throw std::invalid_argument(std::format("The read of {} bytes at byte {} passes the end of the message of {} bytes.", count, position, bytes.size()));
    }

    const std::span<const std::byte> field = bytes.subspan(position, count);
    position += count;
    return field;
}

} // namespace haylen::core
