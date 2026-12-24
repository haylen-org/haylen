#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <stdexcept>
#include <vector>

namespace haylen::core {

// Removes many values of a vector by their places in one pass, whose cost follows the length of the vector and not the number of places.
class IndexRemoval final {
  public:
    // Throws `std::out_of_range` for a place past the end, and `std::invalid_argument` for places that do not ascend, such as one that comes twice.
    static void check(std::span<const std::uint32_t> places, std::size_t count) {
        if (std::ranges::adjacent_find(places, std::greater_equal<>{}) != places.end()) {
            throw std::invalid_argument("The places to remove ascend, and each one comes once.");
        }

        if (!places.empty() && places.back() >= count) {
            throw std::out_of_range("A place to remove is out of range.");
        }
    }

    // Takes places that `check` accepted for the size of the vector.
    template <typename Value> static void apply(std::vector<Value>& values, std::span<const std::uint32_t> places) {
        if (places.empty()) {
            return;
        }

        auto kept = values.begin() + static_cast<std::ptrdiff_t>(places.front());
        for (std::size_t index = 0; index < places.size(); ++index) {
            const auto begin = values.begin() + static_cast<std::ptrdiff_t>(places[index]) + 1;
            const auto end = index + 1 < places.size() ? values.begin() + static_cast<std::ptrdiff_t>(places[index + 1]) : values.end();
            kept = std::move(begin, end, kept);
        }

        values.erase(kept, values.end());
    }
};

} // namespace haylen::core
