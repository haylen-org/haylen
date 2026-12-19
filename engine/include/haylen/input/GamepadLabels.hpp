#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {

// How a gamepad labels its face buttons, by their layout: letters with A at the bottom and B on the right, letters with B at the bottom and A on the right, or shapes. Prompts pick their pictures from it, while bindings keep naming the buttons by their place.
enum class GamepadLabels : std::uint8_t {
    Unknown,
    Letters,
    SwappedLetters,
    Shapes,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<input::GamepadLabels> : EnumTable<input::GamepadLabels> {
    static constexpr std::array<Entry, 4> kNames{{{"unknown", Value::Unknown}, {"letters", Value::Letters}, {"swappedLetters", Value::SwappedLetters}, {"shapes", Value::Shapes}}};
};

} // namespace haylen::core
