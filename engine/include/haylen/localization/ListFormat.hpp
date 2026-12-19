#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"

namespace haylen::localization {

// Joins items into a list in a language, such as "apples, pears, and plums" or "red or blue". The language is a tag in the canonical form that `Catalog::normalizeTag` returns.
class ListFormat final {
  public:
    enum class Type : std::uint8_t {
        And,
        Or,
    };

    [[nodiscard]] static std::string format(std::string_view language, std::span<const std::string> items, Type type = Type::And);
};

} // namespace haylen::localization

namespace haylen::core {

template <> struct EnumNames<haylen::localization::ListFormat::Type> : EnumTable<haylen::localization::ListFormat::Type> {
    static constexpr std::array<Entry, 2> kNames{{{"and", Value::And}, {"or", Value::Or}}};
};

} // namespace haylen::core
