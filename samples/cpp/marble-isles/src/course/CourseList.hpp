#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace marble {

// The courses in the order that they open, by the names of their files.
class CourseList final {
  public:
    static constexpr std::array<std::string_view, 4> kNames{"meadow", "ridge", "garden", "frost"};

    [[nodiscard]] static constexpr std::size_t size() noexcept {
        return kNames.size();
    }
    [[nodiscard]] static constexpr bool hasNext(std::size_t index) noexcept {
        return index + 1 < kNames.size();
    }
};

} // namespace marble
