#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {

// How the content of an area that scrolls flings and what it does past its ends. `Platform` takes the feel of the system the app runs on: `Bounce` on Apple platforms, `Stretch` on Android, and `Clamp` for the wheels and trackpads of Windows, Linux and the web, whose touch screens bounce. `Bounce` decelerates as the scroll views of Apple platforms do and pulls the content past an end like a rubber band, `Stretch` flings along the curve of the lists of Android and stretches the content along its axis past an end, as Android 12 and later do, and `Clamp` stops the content at its ends.
enum class ScrollPhysics : std::uint8_t {
    Platform,
    Bounce,
    Stretch,
    Clamp,
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::ScrollPhysics> : EnumTable<ui::ScrollPhysics> {
    static constexpr std::array<Entry, 4> kNames{{{"platform", Value::Platform}, {"bounce", Value::Bounce}, {"stretch", Value::Stretch}, {"clamp", Value::Clamp}}};
};

} // namespace haylen::core
