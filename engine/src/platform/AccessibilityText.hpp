#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/platform/AccessibilityElement.hpp"

namespace haylen::platform {

// Places in the text of an accessible element in the units that the screen readers of the platforms count, so a host speaks of its characters as its platform does.
class AccessibilityText final {
  public:
    enum class Unit : std::uint8_t {
        Utf16,
        CodePoint,
    };

    // The start of each character of the value in the unit, which is empty for an element without characters.
    [[nodiscard]] static std::vector<std::uint32_t> getStarts(const AccessibilityElement& element, Unit unit);

    // The character that holds a place in the unit, where a place at or past the end of the value is the count of the characters.
    [[nodiscard]] static std::uint32_t findCharacter(std::span<const std::uint32_t> starts, std::uint32_t place, std::uint32_t length) noexcept;

    // The length of the value in the unit.
    [[nodiscard]] static std::uint32_t getLength(const AccessibilityElement& element, Unit unit) noexcept;

  private:
    [[nodiscard]] static std::uint32_t getLength(std::string_view text, Unit unit) noexcept;
};

} // namespace haylen::platform
