#include "haylen/core/Hex.hpp"

#include <charconv>
#include <cstddef>
#include <system_error>

namespace haylen::core {

std::optional<std::vector<std::uint8_t>> Hex::decode(std::string_view text) {
    if (text.size() % 2 != 0) {
        return std::nullopt;
    }

    std::vector<std::uint8_t> bytes;
    bytes.reserve(text.size() / 2);
    for (std::size_t start = 0; start < text.size(); start += 2) {
        const std::string_view digits = text.substr(start, 2);
        std::uint8_t byte = 0;
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), byte, 16);
        if (error != std::errc() || end != digits.data() + digits.size()) {
            return std::nullopt;
        }

        bytes.push_back(byte);
    }

    return bytes;
}

std::string Hex::encode(std::span<const std::uint8_t> bytes) {
    std::string text;
    text.reserve(bytes.size() * 2);
    for (const std::uint8_t byte : bytes) {
        text.push_back(kDigits[byte >> 4U]);
        text.push_back(kDigits[byte & 0xFU]);
    }

    return text;
}

} // namespace haylen::core
