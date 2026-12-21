#include "haylen/core/ByteWriter.hpp"

namespace haylen::core {

void ByteWriter::writeVarint(std::uint64_t value) {
    while (value >= 0x80U) {
        bytes.push_back(static_cast<std::byte>((value & 0x7FU) | 0x80U));
        value >>= 7U;
    }

    bytes.push_back(static_cast<std::byte>(value));
}

// Zigzag puts small negative numbers next to small positive ones, so both take few bytes: 0, -1, 1 and -2 become 0, 1, 2 and 3.
void ByteWriter::writeSignedVarint(std::int64_t value) {
    const auto bits = static_cast<std::uint64_t>(value);
    writeVarint((bits << 1U) ^ (value < 0 ? ~std::uint64_t{0} : std::uint64_t{0}));
}

void ByteWriter::writeBytes(std::span<const std::byte> data) {
    bytes.insert(bytes.end(), data.begin(), data.end());
}

} // namespace haylen::core
