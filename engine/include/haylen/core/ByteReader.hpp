#pragma once

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

#include "haylen/core/ByteOrder.hpp"

namespace haylen::core {

// Reads the fields of a binary message from bytes that it does not own, in the forms that `ByteWriter` writes, without copying them. A read that passes the end of the message or a malformed integer of variable length throws `std::invalid_argument` and leaves the position where it was.
class ByteReader final {
  public:
    explicit ByteReader(std::span<const std::byte> data, ByteOrder value = ByteOrder::Little) noexcept : bytes(data), order(value) {}

    template <std::integral T> [[nodiscard]] T readInteger() {
        const std::span<const std::byte> field = take(sizeof(T));
        std::make_unsigned_t<T> bits = 0;
        for (std::size_t index = 0; index < sizeof(T); ++index) {
            const std::size_t shift = order == ByteOrder::Little ? index : sizeof(T) - 1 - index;
            bits |= static_cast<std::make_unsigned_t<T>>(static_cast<std::make_unsigned_t<T>>(field[index]) << (8 * shift));
        }

        return static_cast<T>(bits);
    }

    [[nodiscard]] float readFloat() {
        return std::bit_cast<float>(readInteger<std::uint32_t>());
    }

    [[nodiscard]] double readDouble() {
        return std::bit_cast<double>(readInteger<std::uint64_t>());
    }

    [[nodiscard]] std::uint64_t readVarint();
    [[nodiscard]] std::int64_t readSignedVarint();

    // Returns the next bytes of the message, which stay valid while the bytes that the reader reads do.
    [[nodiscard]] std::span<const std::byte> readBytes(std::size_t count) {
        return take(count);
    }

    void skip(std::size_t count) {
        static_cast<void>(take(count));
    }

    // Moves to a byte of the message, up to its end.
    void setPosition(std::size_t value);

    [[nodiscard]] std::size_t getPosition() const noexcept {
        return position;
    }

    [[nodiscard]] std::size_t getRemaining() const noexcept {
        return bytes.size() - position;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return bytes.size();
    }

    [[nodiscard]] ByteOrder getOrder() const noexcept {
        return order;
    }

  private:
    // The most bytes of an integer of variable length of 64 bits.
    static constexpr std::size_t kMaxVarintBytes = 10;

    [[nodiscard]] std::span<const std::byte> take(std::size_t count);

    std::span<const std::byte> bytes;
    ByteOrder order;
    std::size_t position = 0;
};

} // namespace haylen::core
