#include "runtime/GamepadVendors.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <system_error>

namespace haylen::platform {

input::GamepadLabels GamepadVendors::getLabels(std::uint16_t vendor) noexcept {
    const auto found = std::ranges::find(kVendors, vendor, &std::pair<std::uint16_t, input::GamepadLabels>::first);
    return found == kVendors.end() ? input::GamepadLabels::Unknown : found->second;
}

std::optional<std::uint16_t> GamepadVendors::findInBrowserId(std::string_view id) noexcept {
    constexpr std::string_view kVendor = "Vendor: ";
    if (const std::size_t at = id.find(kVendor); at != std::string_view::npos) {
        return readHex(id.substr(at + kVendor.size(), 4));
    }

    if (const std::size_t dash = id.find('-'); dash > 0 && dash <= 4) {
        if (const std::optional<std::uint16_t> vendor = readHex(id.substr(0, dash))) {
            return vendor;
        }
    }

    if (namesXInput(id)) {
        return kXInputVendor;
    }

    return std::nullopt;
}

std::optional<std::uint16_t> GamepadVendors::findProductInBrowserId(std::string_view id) noexcept {
    constexpr std::string_view kProduct = "Product: ";
    if (const std::size_t at = id.find(kProduct); at != std::string_view::npos) {
        return readHex(id.substr(at + kProduct.size(), 4));
    }

    const std::size_t first = id.find('-');
    if (first == 0 || first > 4) {
        return std::nullopt;
    }

    const std::size_t second = id.find('-', first + 1);
    if (second == std::string_view::npos || second - first - 1 > 4 || !readHex(id.substr(0, first))) {
        return std::nullopt;
    }

    return readHex(id.substr(first + 1, second - first - 1));
}

std::optional<std::uint16_t> GamepadVendors::readHex(std::string_view text) noexcept {
    std::uint16_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, 16);
    if (text.empty() || error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }

    return value;
}

// Chromium writes `XInput` and Firefox `xinput`.
bool GamepadVendors::namesXInput(std::string_view id) noexcept {
    constexpr std::string_view kXInput = "xinput";
    const auto equalLetters = [](char left, char right) { return std::tolower(static_cast<unsigned char>(left)) == right; };
    return !std::ranges::search(id, kXInput, equalLetters).empty();
}

} // namespace haylen::platform
