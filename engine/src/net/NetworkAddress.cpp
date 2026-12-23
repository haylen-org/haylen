#include "net/NetworkAddress.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <format>
#include <span>
#include <tuple>

namespace haylen::net {

std::optional<NetworkAddress> NetworkAddress::parse(std::string_view text) noexcept {
    if (text.find(':') != std::string_view::npos) {
        return parseV6(text);
    }

    return parseV4(text);
}

std::string NetworkAddress::toText() const {
    if (family == Family::V4) {
        return std::format("{}.{}.{}.{}", bytes[0], bytes[1], bytes[2], bytes[3]);
    }

    std::string text;
    for (std::size_t index = 0; index < bytes.size(); index += 2) {
        const unsigned group = (unsigned{bytes[index]} << 8U) | bytes[index + 1];
        if (index > 0) {
            text += ':';
        }

        text += std::format("{:x}", group);
    }

    return text;
}

NetworkAddress NetworkAddress::getNetwork() const noexcept {
    if (family == Family::V4) {
        return *this;
    }

    NetworkAddress network;
    if (std::ranges::equal(std::span(bytes).first(kMappedPrefix.size()), kMappedPrefix)) {
        std::copy_n(bytes.begin() + kMappedPrefix.size(), 4, network.bytes.begin());
        return network;
    }

    network.family = Family::V6;
    std::copy_n(bytes.begin(), 8, network.bytes.begin());
    return network;
}

bool NetworkAddress::isHost() const noexcept {
    if (family == Family::V4) {
        const bool group = bytes[0] >= 224;
        return bytes[0] != 0 && !group;
    }

    const bool unspecified = std::ranges::all_of(bytes, [](std::uint8_t byte) { return byte == 0; });
    const bool mapped = std::ranges::equal(std::span(bytes).first(kMappedPrefix.size()), kMappedPrefix);
    return !unspecified && !mapped && bytes[0] != 0xFF;
}

bool NetworkAddress::isPrivate() const noexcept {
    if (family == Family::V4) {
        const bool machine = bytes[0] == 127;
        const bool network = bytes[0] == 10 || (bytes[0] == 172 && (bytes[1] & 0xF0U) == 16) || (bytes[0] == 192 && bytes[1] == 168);
        const bool provider = bytes[0] == 100 && (bytes[1] & 0xC0U) == 64;
        return machine || network || provider || isLink();
    }

    const bool machine = bytes.back() == 1 && std::ranges::all_of(std::span(bytes).first(15), [](std::uint8_t byte) { return byte == 0; });
    const bool network = (bytes[0] & 0xFEU) == 0xFC;
    return machine || network || isLink();
}

bool NetworkAddress::isLink() const noexcept {
    return family == Family::V4 ? bytes[0] == 169 && bytes[1] == 254 : bytes[0] == 0xFE && (bytes[1] & 0xC0U) == 0x80;
}

std::optional<NetworkAddress> NetworkAddress::parseV4(std::string_view text) noexcept {
    NetworkAddress address;
    std::size_t index = 0;
    const char* cursor = text.data();
    const char* const end = text.data() + text.size();
    while (index < 4) {
        unsigned value = 0;
        const auto [next, error] = std::from_chars(cursor, end, value);
        if (error != std::errc{} || next == cursor || next - cursor > 3 || value > 255) {
            return std::nullopt;
        }

        address.bytes[index++] = static_cast<std::uint8_t>(value);
        cursor = next;
        if (index < 4) {
            if (cursor == end || *cursor != '.') {
                return std::nullopt;
            }
            ++cursor;
        }
    }

    if (cursor != end) {
        return std::nullopt;
    }

    return address;
}

// The zone of a link-local address, such as "%en0", names an interface of this machine and no part of the address.
std::optional<NetworkAddress> NetworkAddress::parseV6(std::string_view text) noexcept {
    text = text.substr(0, text.find('%'));
    NetworkAddress address{.family = Family::V6};

    const std::size_t gap = text.find("::");
    const std::string_view head = gap == std::string_view::npos ? text : text.substr(0, gap);
    const std::string_view tail = gap == std::string_view::npos ? std::string_view{} : text.substr(gap + 2);
    if (tail.find("::") != std::string_view::npos) {
        return std::nullopt;
    }

    // The groups before and after the gap, which the gap pushes apart to fill the 16 bytes.
    std::array<std::uint8_t, 16> front{};
    std::array<std::uint8_t, 16> back{};
    std::size_t frontSize = 0;
    std::size_t backSize = 0;
    for (const auto& [part, bytes, size] : {std::tuple{head, &front, &frontSize}, std::tuple{tail, &back, &backSize}}) {
        std::string_view rest = part;
        while (!rest.empty()) {
            const std::size_t colon = rest.find(':');
            const std::string_view group = rest.substr(0, colon);
            if (colon == std::string_view::npos && group.find('.') != std::string_view::npos) {
                const std::optional<NetworkAddress> embedded = parseV4(group);
                if (!embedded || *size + 4 > bytes->size()) {
                    return std::nullopt;
                }

                std::copy_n(embedded->bytes.begin(), 4, bytes->begin() + static_cast<std::ptrdiff_t>(*size));
                *size += 4;
                break;
            }

            const std::optional<std::uint16_t> value = parseGroup(group);
            if (!value || *size + 2 > bytes->size()) {
                return std::nullopt;
            }

            (*bytes)[(*size)++] = static_cast<std::uint8_t>(*value >> 8U);
            (*bytes)[(*size)++] = static_cast<std::uint8_t>(*value & 0xFFU);
            rest = colon == std::string_view::npos ? std::string_view{} : rest.substr(colon + 1);
            if (colon != std::string_view::npos && rest.empty()) {
                return std::nullopt;
            }
        }
    }

    const std::size_t written = frontSize + backSize;
    if (written > 16 || (gap == std::string_view::npos && written != 16) || (gap != std::string_view::npos && written == 16)) {
        return std::nullopt;
    }

    std::copy_n(front.begin(), frontSize, address.bytes.begin());
    std::copy_n(back.begin(), backSize, address.bytes.end() - static_cast<std::ptrdiff_t>(backSize));
    return address;
}

std::optional<std::uint16_t> NetworkAddress::parseGroup(std::string_view text) noexcept {
    if (text.empty() || text.size() > 4) {
        return std::nullopt;
    }

    std::uint16_t value = 0;
    const auto [next, error] = std::from_chars(text.data(), text.data() + text.size(), value, 16);
    if (error != std::errc{} || next != text.data() + text.size()) {
        return std::nullopt;
    }

    return value;
}

} // namespace haylen::net
