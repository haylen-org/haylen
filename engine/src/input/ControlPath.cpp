#include "haylen/input/ControlPath.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

namespace haylen::input {

ControlPath ControlPath::parse(std::string_view path) {
    const std::size_t close = path.find(">/");
    if (!path.starts_with('<') || close == std::string_view::npos) {
        throw std::invalid_argument(std::format("The path \"{}\" names no control. Write a path as \"<layout>/control\", such as \"<wheel>/steer\".", path));
    }

    const ControlPath parsed{.layout = path.substr(1, close - 1), .control = path.substr(close + 2)};
    if (!isName(parsed.layout) || !isName(parsed.control)) {
        throw std::invalid_argument(std::format("The path \"{}\" names no control. Its layout and its control are words in camel case, such as \"<wheel>/steer\".", path));
    }

    return parsed;
}

bool ControlPath::isPath(std::string_view text) noexcept {
    const std::size_t close = text.find(">/");
    if (!text.starts_with('<') || close == std::string_view::npos) {
        return false;
    }

    return isName(text.substr(1, close - 1)) && isName(text.substr(close + 2));
}

bool ControlPath::isName(std::string_view name) noexcept {
    if (name.empty() || name.front() < 'a' || name.front() > 'z') {
        return false;
    }

    return std::ranges::all_of(name, [](char letter) { return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9'); });
}

} // namespace haylen::input
