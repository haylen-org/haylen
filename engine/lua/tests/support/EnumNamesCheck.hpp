#pragma once

#include "haylen/core/EnumNames.hpp"

namespace haylen::test {

// Checks the names of the enums that cross the Lua boundary.
class EnumNamesCheck final {
  public:
    // Whether every value up to the last one has a name that reads back as the same value.
    template <haylen::core::NamedEnum Enum> [[nodiscard]] static bool namesEveryValue(Enum last) {
        for (int value = 0; value <= static_cast<int>(last); ++value) {
            const auto original = static_cast<Enum>(value);
            if (haylen::core::EnumNames<Enum>::name(original).empty() || haylen::core::EnumNames<Enum>::fromName(haylen::core::EnumNames<Enum>::name(original)) != original) {
                return false;
            }
        }

        return true;
    }
};

} // namespace haylen::test
