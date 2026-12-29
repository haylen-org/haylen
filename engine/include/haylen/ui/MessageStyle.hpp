#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/core/EnumTable.hpp"
#include "haylen/ui/MessageStack.hpp"

namespace haylen::ui {

// How the messages of a style behave, which `MessageStyles` keeps by name: the built-in `toast`, `snackbar` and `banner` and the styles that the app and its plugins add, such as a bubble of a chat. The theme paints every style, and a message keeps what its style says from the moment it is shown. A style sets where its messages stack when they name no position, how long they stay without an action and with one, how many of them a list shows at once, whether one of a higher priority replaces the one that shows, whether they fill the width of their stack, which corners of the theme round them and how far they travel as they come in.
struct MessageStyle {
    // The corners that round the messages of a style: a pill of the theme metric `toastRadius`, or the corners of the controls or of the panels of the theme.
    enum class Corners : std::uint8_t {
        Pill,
        Control,
        Panel,
    };

    // How far a message travels as it comes in: the margin of its stack, or its whole height past the edge, as a banner drops in under the status bar.
    enum class Travel : std::uint8_t {
        Margin,
        Height,
    };

    MessageStack::Position position = MessageStack::Position::Bottom;

    // How long a message stays in seconds without an action and with one, which the person needs time to reach, where zero keeps it until something lets it go.
    float duration = 3.0F;
    float actionDuration = 3.0F;

    // How many messages of the style a list shows at once, or nothing for the theme metric `toastLimit`.
    std::optional<std::size_t> limit{};
    bool replaces = false;
    bool fill = false;
    Corners corners = Corners::Pill;
    Travel travel = Travel::Margin;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::MessageStyle::Corners> : EnumTable<haylen::ui::MessageStyle::Corners> {
    static constexpr std::array<Entry, 3> kNames{{{"pill", Value::Pill}, {"control", Value::Control}, {"panel", Value::Panel}}};
};

template <> struct EnumNames<haylen::ui::MessageStyle::Travel> : EnumTable<haylen::ui::MessageStyle::Travel> {
    static constexpr std::array<Entry, 2> kNames{{{"margin", Value::Margin}, {"height", Value::Height}}};
};

} // namespace haylen::core
