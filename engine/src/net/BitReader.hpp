#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace haylen::net {

// Reads the fields of a message that `BitWriter` wrote from bytes that it does not own. A read that passes the end of the message or a number too long for 32 bits throws the failure `Failure::Code::BadData`.
class BitReader final {
  public:
    explicit BitReader(std::span<const std::byte> data) noexcept : bytes(data) {}

    // Reads from 0 to 32 bits.
    [[nodiscard]] std::uint32_t read(unsigned bits);

    [[nodiscard]] bool readFlag() {
        return read(1) != 0;
    }

    [[nodiscard]] std::uint32_t readNumber();

    // Reports a message whose fields hold what no writer writes.
    [[noreturn]] static void throwDamaged();

  private:
    std::span<const std::byte> bytes;
    std::size_t position = 0;
};

} // namespace haylen::net
