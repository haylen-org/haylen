#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace marble {

// What the launch arguments ask for: a run on a course at once, from its start or from one of its checkpoints, such as for a capture or a UI test.
struct Launch {
    std::optional<std::size_t> course;
    std::size_t checkpoint = 0;

    // Reads `--course <name>` and `--checkpoint <number>`. Throws `std::invalid_argument` with a sentence that says what the argument takes.
    [[nodiscard]] static Launch read(std::span<const std::string> arguments);

  private:
    [[nodiscard]] static std::optional<std::string_view> find(std::span<const std::string> arguments, std::string_view name);
    [[nodiscard]] static std::size_t readCourse(std::string_view name);
    [[nodiscard]] static std::size_t readCheckpoint(std::string_view number);
};

} // namespace marble
