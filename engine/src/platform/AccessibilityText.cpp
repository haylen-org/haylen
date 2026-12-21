#include "platform/AccessibilityText.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string_view>

#include "haylen/core/Utf8.hpp"

namespace haylen::platform {

std::vector<std::uint32_t> AccessibilityText::getStarts(const AccessibilityElement& element, Unit unit) {
    std::vector<std::uint32_t> starts;
    starts.reserve(element.text.graphemes.size());
    const std::string_view value = element.value;
    std::size_t offset = 0;
    std::uint32_t place = 0;
    for (const std::uint32_t length : element.text.graphemes) {
        starts.push_back(place);
        place += getLength(value.substr(offset, length), unit);
        offset += length;
    }

    return starts;
}

std::uint32_t AccessibilityText::findCharacter(std::span<const std::uint32_t> starts, std::uint32_t place, std::uint32_t length) noexcept {
    if (place >= length) {
        return static_cast<std::uint32_t>(starts.size());
    }

    const auto after = std::ranges::upper_bound(starts, place);
    return static_cast<std::uint32_t>(std::distance(starts.begin(), after)) - 1U;
}

std::uint32_t AccessibilityText::getLength(const AccessibilityElement& element, Unit unit) noexcept {
    return getLength(element.value, unit);
}

std::uint32_t AccessibilityText::getLength(std::string_view text, Unit unit) noexcept {
    std::uint32_t length = 0;
    std::size_t offset = 0;
    while (offset < text.size()) {
        const char32_t codePoint = core::Utf8::decode(text, offset);
        const bool paired = unit == Unit::Utf16 && codePoint > U'\U0000FFFF';
        length += paired ? 2U : 1U;
    }

    return length;
}

} // namespace haylen::platform
