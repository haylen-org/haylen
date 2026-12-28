#include "app/Launch.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <stdexcept>

#include "course/CourseList.hpp"

namespace marble {

Launch Launch::read(std::span<const std::string> arguments) {
    Launch launch;
    if (const auto course = find(arguments, "--course")) {
        launch.course = readCourse(*course);
    }
    if (const auto checkpoint = find(arguments, "--checkpoint")) {
        launch.checkpoint = readCheckpoint(*checkpoint);
    }

    return launch;
}

std::optional<std::string_view> Launch::find(std::span<const std::string> arguments, std::string_view name) {
    const auto found = std::ranges::find(arguments, name);
    if (found == arguments.end()) {
        return std::nullopt;
    }
    if (found + 1 == arguments.end()) {
        throw std::invalid_argument(std::format("The launch argument \"{}\" needs a value after it.", name));
    }

    return *(found + 1);
}

std::size_t Launch::readCourse(std::string_view name) {
    const auto found = std::ranges::find(CourseList::kNames, name);
    if (found == CourseList::kNames.end()) {
        throw std::invalid_argument(std::format("The launch argument \"--course\" takes \"meadow\", \"ridge\", \"garden\" or \"frost\", not \"{}\".", name));
    }

    return static_cast<std::size_t>(found - CourseList::kNames.begin());
}

std::size_t Launch::readCheckpoint(std::string_view number) {
    std::size_t value = 0;
    const auto result = std::from_chars(number.data(), number.data() + number.size(), value);
    if (result.ec != std::errc{} || result.ptr != number.data() + number.size()) {
        throw std::invalid_argument(std::format("The launch argument \"--checkpoint\" takes a whole number, not \"{}\".", number));
    }

    return value;
}

} // namespace marble
