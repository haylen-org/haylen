#include "text/CharacterSet.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <stdexcept>

#include "haylen/core/Utf8.hpp"

namespace haylen::text {

CharacterSet::CharacterSet(std::string_view value) : text(value) {
    const std::u32string characters = core::Utf8::decode(value);
    for (std::size_t index = 0; index < characters.size(); ++index) {
        const bool range = index + 2 < characters.size() && characters[index + 1] == U'-';
        if (!range) {
            ranges.push_back({.first = characters[index], .last = characters[index]});
            continue;
        }

        const char32_t last = characters[index + 2];
        if (last < characters[index]) {
            std::string named;
            for (std::size_t part = index; part <= index + 2; ++part) {
                core::Utf8::append(named, characters[part]);
            }

            throw std::invalid_argument(std::format("the range \"{}\" runs backward, so write its first character first", named));
        }

        ranges.push_back({.first = characters[index], .last = last});
        index += 2;
    }
}

bool CharacterSet::contains(char32_t codePoint) const noexcept {
    return std::ranges::any_of(ranges, [codePoint](const Range& range) { return codePoint >= range.first && codePoint <= range.last; });
}

} // namespace haylen::text
