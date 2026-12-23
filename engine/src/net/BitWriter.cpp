#include "net/BitWriter.hpp"

#include <algorithm>

namespace haylen::net {

void BitWriter::write(std::uint32_t value, unsigned bits) {
    while (bits > 0) {
        const auto offset = static_cast<unsigned>(count % 8);
        if (offset == 0) {
            bytes.push_back(std::byte{0});
        }

        const unsigned taken = std::min(8 - offset, bits);
        const std::uint32_t part = value & ((1U << taken) - 1U);
        bytes.back() |= static_cast<std::byte>(part << offset);
        value >>= taken;
        bits -= taken;
        count += taken;
    }
}

void BitWriter::writeNumber(std::uint32_t value) {
    do {
        write(value & 0xFU, 4);
        value >>= 4U;
        writeFlag(value != 0);
    } while (value != 0);
}

void BitWriter::truncate(std::size_t bits) {
    bytes.resize((bits + 7) / 8);
    count = bits;
    if (bits % 8 != 0) {
        bytes.back() &= static_cast<std::byte>((1U << (bits % 8)) - 1U);
    }
}

} // namespace haylen::net
