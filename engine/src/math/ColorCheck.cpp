#include "math/ColorCheck.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

namespace haylen::math {

void ColorCheck::check(const Color& color, std::string_view property, std::string_view owner) {
    if (!color.isFinite()) {
        throw std::invalid_argument(std::format("The \"{}\" of {} must be a color of finite numbers.", property, owner));
    }
}

void ColorCheck::check(std::span<const Color> colors, std::string_view property, std::string_view owner) {
    if (!std::ranges::all_of(colors, &Color::isFinite)) {
        throw std::invalid_argument(std::format("The \"{}\" of {} must be colors of finite numbers.", property, owner));
    }
}

} // namespace haylen::math
