#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace haylen::net {

// The variable-length integer of QUIC and HTTP/3, which the two high bits of its first byte size as 1, 2, 4 or 8 bytes in network order, so it holds values up to 2 to the 62 minus 1.
class QuicVarint final {
  public:
    static constexpr std::uint64_t kMax = (std::uint64_t{1} << 62U) - 1;
    static constexpr std::size_t kMaxSize = 8;

    // The bytes that a value takes. The value is at most `kMax`.
    [[nodiscard]] static std::size_t sizeOf(std::uint64_t value) noexcept;

    // Writes a value, and throws `std::invalid_argument` for one larger than `kMax`.
    static void write(std::vector<std::byte>& output, std::uint64_t value);

    // Reads the value at the start of the bytes and returns the bytes it took, or 0 while its bytes have not all arrived.
    [[nodiscard]] static std::size_t read(std::span<const std::byte> bytes, std::uint64_t& value) noexcept;
};

} // namespace haylen::net
