#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace haylen::net {

// Builds a message whose fields take as many bits as they need, from the lowest bit of each byte up, in one buffer that it keeps between messages.
class BitWriter final {
  public:
    // The most bits that `writeNumber` takes, which writes groups of 4 bits with one bit each that tells whether another group follows.
    static constexpr std::size_t kMaxNumberBits = 40;

    // Writes the lowest bits of a value, from 0 to 32 of them.
    void write(std::uint32_t value, unsigned bits);

    void writeFlag(bool value) {
        write(value ? 1U : 0U, 1);
    }

    // Writes a number that is mostly small, such as an identifier.
    void writeNumber(std::uint32_t value);

    // Goes back to an earlier size of the message, which drops the fields after it.
    void truncate(std::size_t bits);

    void clear() noexcept {
        bytes.clear();
        count = 0;
    }

    [[nodiscard]] std::size_t getBitCount() const noexcept {
        return count;
    }

    // The message, whose last byte ends in zero bits.
    [[nodiscard]] std::span<const std::byte> getBytes() const noexcept {
        return bytes;
    }

  private:
    std::vector<std::byte> bytes;
    std::size_t count = 0;
};

} // namespace haylen::net
