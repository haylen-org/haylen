#include "net/quic/QuicVarint.hpp"

#include <stdexcept>

namespace haylen::net {

std::size_t QuicVarint::sizeOf(std::uint64_t value) noexcept {
    if (value < (std::uint64_t{1} << 6U)) {
        return 1;
    }

    if (value < (std::uint64_t{1} << 14U)) {
        return 2;
    }

    return value < (std::uint64_t{1} << 30U) ? 4 : 8;
}

void QuicVarint::write(std::vector<std::byte>& output, std::uint64_t value) {
    if (value > kMax) {
        throw std::invalid_argument("The connection cannot write a number larger than 2 to the 62 minus 1.");
    }

    const std::size_t size = sizeOf(value);
    const std::uint64_t prefix = size == 1 ? 0U : size == 2 ? 1U : size == 4 ? 2U : 3U;
    const std::uint64_t encoded = value | (prefix << (size * 8 - 2));
    for (std::size_t index = size; index > 0; --index) {
        output.push_back(static_cast<std::byte>((encoded >> ((index - 1) * 8)) & 0xFFU));
    }
}

std::size_t QuicVarint::read(std::span<const std::byte> bytes, std::uint64_t& value) noexcept {
    if (bytes.empty()) {
        return 0;
    }

    const auto first = std::to_integer<std::uint64_t>(bytes.front());
    const std::size_t size = std::size_t{1} << (first >> 6U);
    if (bytes.size() < size) {
        return 0;
    }

    std::uint64_t result = first & 0x3FU;
    for (std::size_t index = 1; index < size; ++index) {
        result = (result << 8U) | std::to_integer<std::uint64_t>(bytes[index]);
    }

    value = result;
    return size;
}

} // namespace haylen::net
