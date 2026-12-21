#pragma once

#include <cstddef>

#include "haylen/math/Color.hpp"

namespace haylen::text {

// A color for the characters of plain text from the code point `begin` up to the code point `end`, counted from the start of the text, which replaces the color of the style there, as the syntax colors of code do.
struct ColorRun {
    std::size_t begin = 0;
    std::size_t end = 0;
    math::Color color = math::Color::white();

    friend bool operator==(const ColorRun&, const ColorRun&) = default;
};

} // namespace haylen::text
