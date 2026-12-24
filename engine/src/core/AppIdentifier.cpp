#include "core/AppIdentifier.hpp"

#include <array>
#include <cstdint>
#include <span>

#include "content/crypto/Hasher.hpp"
#include "haylen/core/Hex.hpp"

namespace haylen::core {

std::string AppIdentifier::fromLocation(std::string_view location) {
    // The name keeps its ASCII letters in lowercase and its digits, without the digits it starts with, since every part of an identifier starts with a letter.
    std::string letters;
    for (const char character : nameOf(location)) {
        const bool digit = character >= '0' && character <= '9';
        const bool lower = character >= 'a' && character <= 'z';
        const bool upper = character >= 'A' && character <= 'Z';
        if (digit && letters.empty()) {
            continue;
        }

        if (digit || lower) {
            letters.push_back(character);
        } else if (upper) {
            letters.push_back(static_cast<char>(character - 'A' + 'a'));
        }

        if (letters.size() == kMaxName) {
            break;
        }
    }

    if (letters.empty()) {
        letters = kFallback;
    }

    const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(location.data()), location.size());
    std::array<std::uint8_t, kDigestSize> digest{};
    content::Hasher(kDigestSize).update(bytes).finish(digest);

    std::string identifier{kPrefix};
    identifier += letters;
    identifier += Hex::encode(digest);
    return identifier;
}

bool AppIdentifier::isWellFormed(std::string_view text) noexcept {
    std::size_t words = 1;
    bool starting = true;
    for (const char character : text) {
        const bool letter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
        if (starting) {
            if (!letter) {
                return false;
            }

            starting = false;
            continue;
        }

        if (character == '.') {
            ++words;
            starting = true;
            continue;
        }

        if (!letter && character != '-' && (character < '0' || character > '9')) {
            return false;
        }
    }

    return words > 1 && !starting;
}

std::string_view AppIdentifier::nameOf(std::string_view location) {
    std::string_view rest = location;
    if (rest.find("://") != std::string_view::npos) {
        rest = rest.substr(0, rest.find_first_of("?#"));
    }

    while (!rest.empty() && (rest.back() == '/' || rest.back() == '\\')) {
        rest.remove_suffix(1);
    }

    const std::size_t separator = rest.find_last_of("/\\");
    return separator == std::string_view::npos ? rest : rest.substr(separator + 1);
}

} // namespace haylen::core
