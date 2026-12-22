#pragma once

#include <string>
#include <string_view>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/ui/MessageStyle.hpp"
#include "haylen/ui/NavigationRegistry.hpp"

namespace haylen::ui {

// The styles of the messages by name, which the properties of a message name: the built-in `toast`, `snackbar` and `banner` and the styles that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it ends. A message keeps what its style said as it was shown, so a style that leaves changes no message that shows.
class MessageStyles final : public NavigationRegistry<MessageStyle> {
  public:
    MessageStyles();

    // Adds a style under a name until the connection is disconnected or its owner ends. Throws `std::invalid_argument` for an empty name and for a duration that is negative or not a number.
    [[nodiscard]] core::Connection add(std::string name, const MessageStyle& style, core::Lifetime owner);

  private:
    // A toast is a pill at the bottom that a list shows the theme limit of at once, a snackbar a bar across the bottom that stays longer with an action, and a banner a card that drops in at the top. One snackbar and one banner show at a time, and one of a higher priority replaces the one that shows.
    static constexpr MessageStyle kToast{};
    static constexpr MessageStyle kSnackbar{.duration = 4.0F, .actionDuration = 6.0F, .limit = 1, .replaces = true, .fill = true, .corners = MessageStyle::Corners::Control, .travel = MessageStyle::Travel::Height};
    static constexpr MessageStyle kBanner{.position = MessageStack::Position::Top, .duration = 5.0F, .actionDuration = 5.0F, .limit = 1, .replaces = true, .fill = true, .corners = MessageStyle::Corners::Panel, .travel = MessageStyle::Travel::Height};
};

} // namespace haylen::ui
