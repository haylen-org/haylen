#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Theme.hpp"

namespace haylen::platform {

// A display that the device shows pictures on: a monitor of a desktop, the screen of a phone, a tablet or a TV, an external display attached to one, or a screen that a browser lets the page see. The id stays the same while the display stays connected, and across runs where the platform knows the display again, while the place of the display in the list changes as others connect and disconnect. The bounds cover the whole display and the work area is the part apps may use, without the taskbar, the Dock, the menu bar or the bars of the system, both in points. The displays of a desktop share its points, with y down from the top left corner of the primary display, while each display of a platform without a desktop has its own points from its top left corner. The pixel density is the number of pixels in a point, a refresh rate of 0 means that the platform does not tell it, and the headroom is the brightest light that the display shows now as a multiple of the white of standard content, 1 for a display of standard range and where the platform does not tell it. A display comes from the system, or from a plugin that shows the app on a surface of its own, such as the car display of CarPlay, which names the plugin and may tell whether it shows light or dark colors.
struct Display {
    enum class Origin : std::uint8_t {
        System,
        Plugin,
    };

    // A mode that the display can run in for exclusive fullscreen, in pixels.
    struct Mode {
        int width = 0;
        int height = 0;
        float refreshRate = 0.0F;
        float pixelDensity = 1.0F;

        [[nodiscard]] bool operator==(const Mode&) const = default;
    };

    std::string id;
    std::string name{};
    math::Rect2D bounds;
    math::Rect2D workArea;
    float pixelDensity = 1.0F;
    float refreshRate = 0.0F;
    float headroom = 1.0F;
    bool primary = false;
    std::vector<Mode> modes{};
    Origin origin = Origin::System;
    // The id of the plugin that provides the display, or an empty text for a display of the system.
    std::string plugin{};
    // Whether the display shows light or dark colors, which a display tells apart from the theme of the system, such as the night mode of a car.
    std::optional<Theme> appearance{};

    // Returns the mode of the size in pixels at the refresh rate, within a hundredth of a frame per second, or at the highest rate of the size for a rate of 0, or null when the display lists no such mode.
    [[nodiscard]] const Mode* findMode(int width, int height, float rate) const noexcept;

    // Returns the display of a list of at least one that holds most of a frame in desktop points, or the primary display while the frame is off every display.
    [[nodiscard]] static const Display& findHolding(std::span<const Display> displays, const math::Rect2D& frame);

    [[nodiscard]] bool operator==(const Display&) const = default;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::Display::Origin> : EnumTable<haylen::platform::Display::Origin> {
    static constexpr std::array<Entry, 2> kNames{{{"system", Value::System}, {"plugin", Value::Plugin}}};
};

} // namespace haylen::core
