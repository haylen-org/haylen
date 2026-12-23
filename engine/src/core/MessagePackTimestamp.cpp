#include "haylen/core/MessagePackTimestamp.hpp"

#include <format>
#include <stdexcept>
#include <vector>

#include "haylen/core/ByteReader.hpp"

namespace haylen::core {

MessagePackTimestamp::MessagePackTimestamp(std::int64_t secondsSinceEpoch, std::uint32_t nanosecondsOfSecond) : seconds(secondsSinceEpoch), nanoseconds(nanosecondsOfSecond) {
    checkNanoseconds(nanosecondsOfSecond);
}

void MessagePackTimestamp::checkNanoseconds(std::int64_t value) {
    if (value < 0 || value > kMaxNanoseconds) {
        throw std::invalid_argument(std::format("A MessagePack timestamp holds from 0 to 999999999 nanoseconds, and {} is outside that range.", value));
    }
}

// The form of 8 bytes holds the nanoseconds in its upper 30 bits and the seconds in its lower 34.
MessagePackTimestamp MessagePackTimestamp::read(std::span<const std::byte> data) {
    ByteReader reader(data, ByteOrder::Big);
    std::int64_t readSeconds = 0;
    std::uint64_t readNanoseconds = 0;
    switch (data.size()) {
    case 4:
        readSeconds = reader.readInteger<std::uint32_t>();
        break;
    case 8: {
        const auto word = reader.readInteger<std::uint64_t>();
        readNanoseconds = word >> 34;
        readSeconds = static_cast<std::int64_t>(word & static_cast<std::uint64_t>(kMaxSeconds64));
        break;
    }
    case 12:
        readNanoseconds = reader.readInteger<std::uint32_t>();
        readSeconds = reader.readInteger<std::int64_t>();
        break;
    default:
        throw std::invalid_argument(std::format("The bytes are not valid MessagePack: a timestamp of {} bytes is none of its forms of 4, 8 and 12 bytes.", data.size()));
    }

    if (readNanoseconds > kMaxNanoseconds) {
        throw std::invalid_argument(std::format("The bytes are not valid MessagePack: a timestamp holds {} nanoseconds, above 999999999.", readNanoseconds));
    }

    return MessagePackTimestamp(readSeconds, static_cast<std::uint32_t>(readNanoseconds));
}

std::optional<MessagePackTimestamp> MessagePackTimestamp::fromJson(const Json& value) {
    if (!value.is_binary() || !value.get_binary().has_subtype() || value.get_binary().subtype() != kJsonSubtype) {
        return std::nullopt;
    }

    const std::vector<std::uint8_t>& bytes = value.get_binary();
    return read(std::as_bytes(std::span(bytes.data(), bytes.size())));
}

// Each form writes its integers big-endian, as every number of MessagePack is.
void MessagePackTimestamp::put(std::array<std::byte, 12>& storage, std::size_t offset, std::uint64_t value, std::size_t width) noexcept {
    for (std::size_t index = 0; index < width; ++index) {
        storage[offset + index] = static_cast<std::byte>(value >> (8 * (width - 1 - index)));
    }
}

std::span<const std::byte> MessagePackTimestamp::write(std::array<std::byte, 12>& storage) const noexcept {
    if (seconds < 0 || seconds > kMaxSeconds64) {
        put(storage, 0, nanoseconds, 4);
        put(storage, 4, static_cast<std::uint64_t>(seconds), 8);
        return std::span<const std::byte>(storage);
    }

    const std::uint64_t word = (std::uint64_t{nanoseconds} << 34) | static_cast<std::uint64_t>(seconds);
    const std::size_t width = (word >> 32) == 0 ? 4 : 8;
    put(storage, 0, word, width);
    return std::span<const std::byte>(storage).first(width);
}

Json MessagePackTimestamp::toJson() const {
    std::array<std::byte, 12> storage{};
    const std::span<const std::byte> data = write(storage);
    const auto* first = reinterpret_cast<const std::uint8_t*>(data.data());
    return Json::binary(std::vector<std::uint8_t>(first, first + data.size()), kJsonSubtype);
}

} // namespace haylen::core
