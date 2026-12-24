// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `cd48d8e35896806ac003230affcd865ddb304abdb1a401d5fe70a2e5399fc8e3`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {
// The kind of device the player used last, which lets an app show matching prompts.
enum class InputDevice : std::uint32_t {
    KeyboardMouse,
    Touch,
    Gamepad,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::InputDevice> : EnumTable<haylen::input::InputDevice> {
    static constexpr std::array<Entry, 3> kNames{{{"keyboardMouse", Value::KeyboardMouse}, {"touch", Value::Touch}, {"gamepad", Value::Gamepad}}};
};

} // namespace haylen::core
