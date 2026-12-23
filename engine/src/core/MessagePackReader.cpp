#include "haylen/core/MessagePackReader.hpp"

#include <limits>
#include <stdexcept>
#include <string>

namespace haylen::core {

void MessagePackReader::fail(std::string_view reason) {
    throw std::invalid_argument("The bytes are not valid MessagePack: " + std::string(reason) + ".");
}

std::uint64_t MessagePackReader::readLength(std::size_t size, std::string_view reason) {
    if (reader.getRemaining() < size) {
        fail(reason);
    }

    switch (size) {
    case 1:
        return reader.readInteger<std::uint8_t>();
    case 2:
        return reader.readInteger<std::uint16_t>();
    case 4:
        return reader.readInteger<std::uint32_t>();
    default:
        return reader.readInteger<std::uint64_t>();
    }
}

void MessagePackReader::need(std::size_t size) const {
    if (reader.getRemaining() < size) {
        fail("a value runs past its end");
    }
}

std::span<const std::byte> MessagePackReader::readSpan(std::uint64_t length) {
    if (reader.getRemaining() < length) {
        fail("a value runs past its end");
    }

    return reader.readBytes(static_cast<std::size_t>(length));
}

// Every item takes at least one byte, so a count beyond the bytes that are left cannot be honest.
void MessagePackReader::readCount(Value& value, Kind kind, std::uint64_t count) {
    const std::uint64_t items = kind == Kind::Map ? count * 2 : count;
    if (items > reader.getRemaining()) {
        fail("a container claims more items than its bytes hold");
    }

    value.kind = kind;
    value.count = static_cast<std::uint32_t>(count);
}

void MessagePackReader::readUnsigned(Value& value, std::size_t size) {
    const std::uint64_t number = readLength(size, "a value runs past its end");
    if (number > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        value.kind = Kind::UnsignedInteger;
        value.unsignedInteger = number;
        return;
    }

    value.kind = Kind::Integer;
    value.integer = static_cast<std::int64_t>(number);
}

void MessagePackReader::readSigned(Value& value, std::size_t size) {
    need(size);
    value.kind = Kind::Integer;
    switch (size) {
    case 1:
        value.integer = reader.readInteger<std::int8_t>();
        return;
    case 2:
        value.integer = reader.readInteger<std::int16_t>();
        return;
    case 4:
        value.integer = reader.readInteger<std::int32_t>();
        return;
    default:
        value.integer = reader.readInteger<std::int64_t>();
        return;
    }
}

void MessagePackReader::readExtension(Value& value, std::uint64_t length) {
    need(1);
    value.kind = Kind::Extension;
    value.extension = reader.readInteger<std::int8_t>();
    value.bytes = readSpan(length);
    if (value.extension == MessagePackTimestamp::kType) {
        value.kind = Kind::Timestamp;
        value.timestamp = MessagePackTimestamp::read(value.bytes);
    }
}

MessagePackReader::Value MessagePackReader::read() {
    if (isAtEnd()) {
        fail("it ends before its last value");
    }

    const auto type = reader.readInteger<std::uint8_t>();
    Value value;
    if (type <= 0x7F) {
        value.kind = Kind::Integer;
        value.integer = type;
        return value;
    }

    if (type >= 0xE0) {
        value.kind = Kind::Integer;
        value.integer = static_cast<std::int8_t>(type);
        return value;
    }

    if (type <= 0x8F) {
        readCount(value, Kind::Map, type & 0x0FU);
        return value;
    }

    if (type <= 0x9F) {
        readCount(value, Kind::Array, type & 0x0FU);
        return value;
    }

    if (type <= 0xBF) {
        value.kind = Kind::Text;
        value.bytes = readSpan(type & 0x1FU);
        return value;
    }

    switch (type) {
    case 0xC0:
        return value;
    case 0xC2:
    case 0xC3:
        value.kind = Kind::Boolean;
        value.boolean = type == 0xC3;
        return value;
    case 0xC4:
    case 0xC5:
    case 0xC6:
        value.kind = Kind::Binary;
        value.bytes = readSpan(readLength(std::size_t{1} << (type - 0xC4U), "it ends inside a length"));
        return value;
    case 0xC7:
    case 0xC8:
    case 0xC9:
        readExtension(value, readLength(std::size_t{1} << (type - 0xC7U), "it ends inside a length"));
        return value;
    case 0xCA:
        need(4);
        value.kind = Kind::Float;
        value.number = reader.readFloat();
        return value;
    case 0xCB:
        need(8);
        value.kind = Kind::Float;
        value.number = reader.readDouble();
        return value;
    case 0xCC:
    case 0xCD:
    case 0xCE:
    case 0xCF:
        readUnsigned(value, std::size_t{1} << (type - 0xCCU));
        return value;
    case 0xD0:
    case 0xD1:
    case 0xD2:
    case 0xD3:
        readSigned(value, std::size_t{1} << (type - 0xD0U));
        return value;
    case 0xD4:
    case 0xD5:
    case 0xD6:
    case 0xD7:
    case 0xD8:
        readExtension(value, std::uint64_t{1} << (type - 0xD4U));
        return value;
    case 0xD9:
    case 0xDA:
    case 0xDB:
        value.kind = Kind::Text;
        value.bytes = readSpan(readLength(std::size_t{1} << (type - 0xD9U), "it ends inside a length"));
        return value;
    case 0xDC:
    case 0xDD:
        readCount(value, Kind::Array, readLength(type == 0xDC ? 2 : 4, "it ends inside a count"));
        return value;
    case 0xDE:
    case 0xDF:
        readCount(value, Kind::Map, readLength(type == 0xDE ? 2 : 4, "it ends inside a count"));
        return value;
    default:
        fail("it holds the byte 0xc1, which no value uses");
    }
}

} // namespace haylen::core
