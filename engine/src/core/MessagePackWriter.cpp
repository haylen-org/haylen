#include "haylen/core/MessagePackWriter.hpp"

#include <array>
#include <bit>
#include <limits>
#include <stdexcept>

namespace haylen::core {

std::uint32_t MessagePackWriter::checkLength(std::size_t length) {
    if (length > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("The value cannot be encoded as MessagePack: a text, a binary value or an extension holds more than 4294967295 bytes.");
    }

    return static_cast<std::uint32_t>(length);
}

void MessagePackWriter::writeLength(std::uint32_t length, std::uint8_t first8, std::uint8_t first16, std::uint8_t first32) {
    if (length <= std::numeric_limits<std::uint8_t>::max()) {
        writer.writeInteger(first8);
        writer.writeInteger(static_cast<std::uint8_t>(length));
        return;
    }

    if (length <= std::numeric_limits<std::uint16_t>::max()) {
        writer.writeInteger(first16);
        writer.writeInteger(static_cast<std::uint16_t>(length));
        return;
    }

    writer.writeInteger(first32);
    writer.writeInteger(length);
}

void MessagePackWriter::writeCount(std::uint32_t count, std::uint8_t fixed, std::uint8_t first16, std::uint8_t first32) {
    if (count <= 0x0F) {
        writer.writeInteger(static_cast<std::uint8_t>(fixed | count));
        return;
    }

    if (count <= std::numeric_limits<std::uint16_t>::max()) {
        writer.writeInteger(first16);
        writer.writeInteger(static_cast<std::uint16_t>(count));
        return;
    }

    writer.writeInteger(first32);
    writer.writeInteger(count);
}

void MessagePackWriter::writeNil() {
    writer.writeInteger(std::uint8_t{0xC0});
}

void MessagePackWriter::writeBoolean(bool value) {
    writer.writeInteger(value ? std::uint8_t{0xC3} : std::uint8_t{0xC2});
}

void MessagePackWriter::writeInteger(std::int64_t value) {
    if (value >= 0) {
        writeUnsignedInteger(static_cast<std::uint64_t>(value));
        return;
    }

    if (value >= -32) {
        writer.writeInteger(static_cast<std::int8_t>(value));
        return;
    }

    if (value >= std::numeric_limits<std::int8_t>::min()) {
        writer.writeInteger(std::uint8_t{0xD0});
        writer.writeInteger(static_cast<std::int8_t>(value));
        return;
    }

    if (value >= std::numeric_limits<std::int16_t>::min()) {
        writer.writeInteger(std::uint8_t{0xD1});
        writer.writeInteger(static_cast<std::int16_t>(value));
        return;
    }

    if (value >= std::numeric_limits<std::int32_t>::min()) {
        writer.writeInteger(std::uint8_t{0xD2});
        writer.writeInteger(static_cast<std::int32_t>(value));
        return;
    }

    writer.writeInteger(std::uint8_t{0xD3});
    writer.writeInteger(value);
}

void MessagePackWriter::writeUnsignedInteger(std::uint64_t value) {
    if (value <= 0x7F) {
        writer.writeInteger(static_cast<std::uint8_t>(value));
        return;
    }

    if (value <= std::numeric_limits<std::uint8_t>::max()) {
        writer.writeInteger(std::uint8_t{0xCC});
        writer.writeInteger(static_cast<std::uint8_t>(value));
        return;
    }

    if (value <= std::numeric_limits<std::uint16_t>::max()) {
        writer.writeInteger(std::uint8_t{0xCD});
        writer.writeInteger(static_cast<std::uint16_t>(value));
        return;
    }

    if (value <= std::numeric_limits<std::uint32_t>::max()) {
        writer.writeInteger(std::uint8_t{0xCE});
        writer.writeInteger(static_cast<std::uint32_t>(value));
        return;
    }

    writer.writeInteger(std::uint8_t{0xCF});
    writer.writeInteger(value);
}

void MessagePackWriter::writeDouble(double value) {
    writer.writeInteger(std::uint8_t{0xCB});
    writer.writeDouble(value);
}

void MessagePackWriter::writeText(std::string_view text) {
    const std::uint32_t length = checkLength(text.size());
    if (length <= 0x1F) {
        writer.writeInteger(static_cast<std::uint8_t>(0xA0U | length));
    } else {
        writeLength(length, 0xD9, 0xDA, 0xDB);
    }

    writer.writeBytes(std::as_bytes(std::span(text.data(), text.size())));
}

void MessagePackWriter::writeBinary(std::span<const std::byte> data) {
    writeLength(checkLength(data.size()), 0xC4, 0xC5, 0xC6);
    writer.writeBytes(data);
}

void MessagePackWriter::writeArray(std::uint32_t count) {
    writeCount(count, 0x90, 0xDC, 0xDD);
}

void MessagePackWriter::writeMap(std::uint32_t count) {
    writeCount(count, 0x80, 0xDE, 0xDF);
}

// The extensions of 1, 2, 4, 8 and 16 bytes have forms without a length.
void MessagePackWriter::writeExtension(std::int8_t type, std::span<const std::byte> data) {
    const std::uint32_t length = checkLength(data.size());
    if (std::has_single_bit(length) && length <= 16) {
        writer.writeInteger(static_cast<std::uint8_t>(0xD4U + static_cast<std::uint32_t>(std::countr_zero(length))));
    } else {
        writeLength(length, 0xC7, 0xC8, 0xC9);
    }

    writer.writeInteger(type);
    writer.writeBytes(data);
}

void MessagePackWriter::writeTimestamp(const MessagePackTimestamp& value) {
    std::array<std::byte, 12> storage{};
    writeExtension(MessagePackTimestamp::kType, value.write(storage));
}

} // namespace haylen::core
