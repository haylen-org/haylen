#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {

// Which ways reach a node that takes the focus. `Navigation` lets the keyboard, gamepads, remotes, screen readers, presses and code move the focus there. `Accessibility` leaves it out of the directions and Tab, so only screen readers, presses and code focus it, such as a heading that a screen reader stops on.
enum class FocusMode : std::uint8_t {
    Navigation,
    Accessibility,
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::FocusMode> : EnumTable<ui::FocusMode> {
    static constexpr std::array<Entry, 2> kNames{{{"navigation", Value::Navigation}, {"accessibility", Value::Accessibility}}};
};

} // namespace haylen::core
