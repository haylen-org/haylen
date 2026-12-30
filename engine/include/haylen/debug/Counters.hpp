#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace haylen::debug {

// Named counters of what parts of the engine did in a frame, such as the draw calls of the frame composer and of each renderer, where the counters of one name add up. The statistics show them in the order their names first came, with their labels.
class Counters final {
  public:
    enum class Unit : std::uint8_t {
        Count,
        Bytes,
    };

    struct Counter {
        std::string_view name;
        std::string_view label;
        std::uint64_t value = 0;
        Unit unit = Unit::Count;
    };

    // Adds to the counter of the name, which starts at the value with the label and the unit when the name is new, a count without one. The name and the label live as long as the program, such as string literals.
    void add(std::string_view name, std::string_view label, std::uint64_t value);
    void add(std::string_view name, std::string_view label, std::uint64_t value, Unit unit);

    // The value of the counter of the name, which is 0 for a name that no part counted.
    [[nodiscard]] std::uint64_t get(std::string_view name) const noexcept;

    // Removes every counter and keeps the storage, so counting the next frame allocates nothing.
    void clear() noexcept;

    [[nodiscard]] std::span<const Counter> getCounters() const noexcept;

  private:
    std::vector<Counter> counters;
};

} // namespace haylen::debug
