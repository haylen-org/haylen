// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `7da68ada68658458bebc1ea6f62d4de1e955ed2e63245c30964537b4c57fe115`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {
// How a gamepad labels its face buttons, by their layout, which glyphs and prompts pick their pictures from, while bindings keep naming the buttons by their place.
enum class GamepadLabels : std::uint32_t {
    Unknown,
    Letters,
    SwappedLetters,
    Shapes,
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::GamepadLabels> : EnumTable<haylen::platform::GamepadLabels> {
    static constexpr std::array<Entry, 4> kNames{{{"unknown", Value::Unknown}, {"letters", Value::Letters}, {"swappedLetters", Value::SwappedLetters}, {"shapes", Value::Shapes}}};
};

} // namespace haylen::core
