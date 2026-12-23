#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/MessagePackTimestamp.hpp"

namespace haylen::core {

// Writes a MessagePack message value by value into one buffer, each in its shortest form, so an encoder writes its own values without building a tree. An array or a map takes its count first, and its items follow it, the key and the value of each entry of a map in turn. A text, a binary value or an extension of more than 4294967295 bytes, which MessagePack cannot hold, throws `std::invalid_argument`. Clearing keeps the buffer, so the next message of the same size allocates nothing.
class MessagePackWriter final {
  public:
    void writeNil();
    void writeBoolean(bool value);
    void writeInteger(std::int64_t value);
    void writeUnsignedInteger(std::uint64_t value);
    void writeDouble(double value);
    void writeText(std::string_view text);
    void writeBinary(std::span<const std::byte> data);
    void writeArray(std::uint32_t count);
    void writeMap(std::uint32_t count);
    void writeExtension(std::int8_t type, std::span<const std::byte> data);

    // Writes the extension of type -1 in the shortest of its forms that holds the instant.
    void writeTimestamp(const MessagePackTimestamp& value);

    void clear() noexcept {
        writer.clear();
    }
    [[nodiscard]] std::span<const std::byte> getBytes() const noexcept {
        return writer.getBytes();
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return writer.size();
    }

  private:
    // Writes the length after the first byte of the shortest of the forms of 8, 16 and 32 bits that holds it, whose first bytes differ by kind.
    void writeLength(std::uint32_t length, std::uint8_t first8, std::uint8_t first16, std::uint8_t first32);
    void writeCount(std::uint32_t count, std::uint8_t fixed, std::uint8_t first16, std::uint8_t first32);
    [[nodiscard]] static std::uint32_t checkLength(std::size_t length);

    ByteWriter writer{ByteOrder::Big};
};

} // namespace haylen::core
