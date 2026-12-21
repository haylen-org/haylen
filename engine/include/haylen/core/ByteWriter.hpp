#pragma once

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

#include "haylen/core/ByteOrder.hpp"

namespace haylen::core {

// Builds a binary message field by field in one buffer that it keeps between messages, so a message allocates nothing once the buffer has grown to its size: integers of a fixed width in the order of the writer, floats in IEEE 754, integers of variable length in LEB128, with signed ones in zigzag, and raw bytes.
class ByteWriter final {
  public:
    explicit ByteWriter(ByteOrder value = ByteOrder::Little) noexcept : order(value) {}

    template <std::integral T> void writeInteger(T value) {
        const auto bits = static_cast<std::make_unsigned_t<T>>(value);
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            const std::size_t shift = order == ByteOrder::Little ? index : sizeof(T) - 1 - index;
            bytes.push_back(static_cast<std::byte>(bits >> (8 * shift)));
        }
    }

    void writeFloat(float value) {
        writeInteger(std::bit_cast<std::uint32_t>(value));
    }

    void writeDouble(double value) {
        writeInteger(std::bit_cast<std::uint64_t>(value));
    }

    void writeVarint(std::uint64_t value);
    void writeSignedVarint(std::int64_t value);
    void writeBytes(std::span<const std::byte> data);

    // Empties the message and keeps the buffer for the next one.
    void clear() noexcept {
        bytes.clear();
    }

    [[nodiscard]] std::span<const std::byte> getBytes() const noexcept {
        return bytes;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return bytes.size();
    }

    [[nodiscard]] ByteOrder getOrder() const noexcept {
        return order;
    }

  private:
    ByteOrder order;
    std::vector<std::byte> bytes;
};

} // namespace haylen::core
