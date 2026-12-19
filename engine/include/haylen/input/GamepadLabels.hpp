// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `963178df056b42458c290ebc4d97e7bee8b7018d13515a7527d5217afea4c2b2`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {
// How a gamepad labels its face buttons, by their layout, which glyphs and prompts pick their pictures from, while bindings keep naming the buttons by their place.
enum class GamepadLabels : std::uint32_t {
    Unknown,
    Letters,
    SwappedLetters,
    Shapes,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::GamepadLabels> : EnumTable<haylen::input::GamepadLabels> {
    static constexpr std::array<Entry, 4> kNames{{{"unknown", Value::Unknown}, {"letters", Value::Letters}, {"swappedLetters", Value::SwappedLetters}, {"shapes", Value::Shapes}}};
};

} // namespace haylen::core
