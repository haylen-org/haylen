#pragma once

#include <cstddef>

namespace haylen::text {

// Where a caret stands in a text that wraps: its position and, where a wrap splits the text so one position ends a row and starts the next, whether it stands at the end of the row before instead of the start of the row after.
struct CaretPlace {
    std::size_t position = 0;
    bool endsRow = false;

    // The same place in a text that starts `begin` positions earlier.
    [[nodiscard]] CaretPlace shifted(std::size_t begin) const noexcept {
        return {.position = begin + position, .endsRow = endsRow};
    }

    [[nodiscard]] bool operator==(const CaretPlace&) const noexcept = default;
};

} // namespace haylen::text
