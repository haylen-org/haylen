#include "haylen/core/Base64.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>

namespace haylen::core {

std::array<int, 256> Base64::makeTable(std::string_view characters) noexcept {
    std::array<int, 256> table{};
    table.fill(-1);
    for (std::size_t index = 0; index < characters.size(); ++index) {
        table[static_cast<unsigned char>(characters[index])] = static_cast<int>(index);
    }

    return table;
}

std::optional<std::vector<std::uint8_t>> Base64::decode(std::string_view text, Alphabet alphabet) {
    static const std::array<int, 256> standard = makeTable(kStandard);
    static const std::array<int, 256> url = makeTable(kUrl);
    const std::array<int, 256>& table = alphabet == Alphabet::Url ? url : standard;
    std::vector<std::uint8_t> bytes;
    bytes.reserve(text.size() / 4 * 3);
    std::uint32_t buffer = 0;
    int bits = 0;
    std::size_t symbols = 0;
    std::size_t padding = 0;
    for (const char character : text) {
        if (std::isspace(static_cast<unsigned char>(character)) != 0) {
            continue;
        }

        if (character == '=') {
            ++padding;
            continue;
        }

        const int value = table[static_cast<unsigned char>(character)];
        if (value < 0 || padding > 0) {
            return std::nullopt;
        }

        ++symbols;
        buffer = (buffer << 6U) | static_cast<std::uint32_t>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            bytes.push_back(static_cast<std::uint8_t>((buffer >> static_cast<unsigned>(bits)) & 0xFFU));
        }
    }

    // Every 4 symbols hold 3 bytes, a last group of 1 symbol holds less than a byte, and padding only fills the last group to 4 symbols.
    const std::size_t rest = symbols % 4;
    const bool paddingFits = padding == 0 || (rest != 0 && rest + padding == 4);
    if (rest == 1 || !paddingFits) {
        return std::nullopt;
    }

    return bytes;
}

// Each group of three bytes is four characters of six bits, and the last group of one or two bytes pads its four characters with `=` in the standard alphabet.
std::string Base64::encode(std::span<const std::uint8_t> bytes, Alphabet alphabet) {
    const std::string_view characters = alphabet == Alphabet::Url ? kUrl : kStandard;
    std::string text;
    text.reserve((bytes.size() + 2) / 3 * 4);
    for (std::size_t start = 0; start < bytes.size(); start += 3) {
        const std::size_t count = std::min<std::size_t>(3, bytes.size() - start);
        std::uint32_t group = 0;
        for (std::size_t index = 0; index < 3; ++index) {
            group = (group << 8U) | (index < count ? bytes[start + index] : 0U);
        }

        for (std::size_t symbol = 0; symbol < 4; ++symbol) {
            const auto value = (group >> (18U - 6U * symbol)) & 0x3FU;
            if (symbol <= count) {
                text.push_back(characters[value]);
            } else if (alphabet == Alphabet::Standard) {
                text.push_back('=');
            }
        }
    }

    return text;
}

} // namespace haylen::core
