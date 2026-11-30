#pragma once

#include "haylen/core/EnumNames.hpp"

namespace haylen::test {

// Checks the names of the enums that cross the Lua boundary.
class EnumNamesCheck final {
  public:
    // Whether every value up to the last one has a name that reads back as the same value.
    template <core::NamedEnum Enum> [[nodiscard]] static bool namesEveryValue(Enum last) {
        for (int value = 0; value <= static_cast<int>(last); ++value) {
            const auto original = static_cast<Enum>(value);
            if (core::EnumNames<Enum>::name(original).empty() || core::EnumNames<Enum>::fromName(core::EnumNames<Enum>::name(original)) != original) {
                return false;
            }
        }

        return true;
    }
};

} // namespace haylen::test
