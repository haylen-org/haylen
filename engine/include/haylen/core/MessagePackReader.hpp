#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/core/ByteReader.hpp"
#include "haylen/core/MessagePackTimestamp.hpp"

namespace haylen::core {

// Reads the values of a MessagePack message one at a time, in the order they appear, without building a tree, so a decoder makes its own values straight from the bytes. An array or a map gives its count, and its items follow it, the key and the value of each entry of a map in turn. Every read checks the bytes it needs first and throws `std::invalid_argument` with `The bytes are not valid MessagePack: <reason>.`, and a container that claims more items than its bytes could hold fails before a decoder reserves room for them. The extension of type -1 is the timestamp of MessagePack, which the reader reads in all three of its forms and refuses in any other.
class MessagePackReader final {
  public:
    enum class Kind : std::uint8_t {
        Nil,
        Boolean,
        Integer,
        UnsignedInteger,
        Float,
        Text,
        Binary,
        Array,
        Map,
        Extension,
        Timestamp,
    };

    // One value: `integer` holds an integer that fits in 64 signed bits and `unsignedInteger` one above them, `number` a float of 32 or 64 bits, `bytes` the bytes of a text, a binary value or an extension, which stay valid while the message does, `count` the items of an array or the entries of a map, `extension` the type of an extension, and `timestamp` the instant of the extension of type -1, the timestamp of MessagePack, whose bytes `bytes` holds as well.
    struct Value {
        Kind kind = Kind::Nil;
        bool boolean = false;
        std::int64_t integer = 0;
        std::uint64_t unsignedInteger = 0;
        double number = 0.0;
        std::span<const std::byte> bytes{};
        std::uint32_t count = 0;
        std::int8_t extension = 0;
        MessagePackTimestamp timestamp{};
    };

    explicit MessagePackReader(std::span<const std::byte> bytes) noexcept : reader(bytes, ByteOrder::Big) {}

    [[nodiscard]] Value read();

    [[nodiscard]] bool isAtEnd() const noexcept {
        return reader.getRemaining() == 0;
    }
    [[nodiscard]] std::size_t getPosition() const noexcept {
        return reader.getPosition();
    }

  private:
    [[noreturn]] static void fail(std::string_view reason);

    void need(std::size_t size) const;
    [[nodiscard]] std::uint64_t readLength(std::size_t size, std::string_view reason);
    [[nodiscard]] std::span<const std::byte> readSpan(std::uint64_t length);
    void readCount(Value& value, Kind kind, std::uint64_t count);
    void readUnsigned(Value& value, std::size_t size);
    void readSigned(Value& value, std::size_t size);
    void readExtension(Value& value, std::uint64_t length);

    ByteReader reader;
};

} // namespace haylen::core
