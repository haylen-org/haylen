#include "haylen/ui/MessageStyles.hpp"

#include <cmath>
#include <format>
#include <memory>
#include <stdexcept>
#include <utility>

#include "haylen/ui/Message.hpp"

namespace haylen::ui {

// The built-in styles stay for the life of the navigation.
MessageStyles::MessageStyles() : NavigationRegistry("message style", "chat.bubble", "Use \"toast\", \"snackbar\", \"banner\" or a style that the app or a plugin added.") {
    addBuiltIn(Message::kToast, std::make_shared<const MessageStyle>(kToast));
    addBuiltIn(Message::kSnackbar, std::make_shared<const MessageStyle>(kSnackbar));
    addBuiltIn(Message::kBanner, std::make_shared<const MessageStyle>(kBanner));
}

core::Connection MessageStyles::add(std::string name, const MessageStyle& style, core::Lifetime owner) {
    for (const float seconds : {style.duration, style.actionDuration}) {
        if (!std::isfinite(seconds) || seconds < 0.0F) {
            throw std::invalid_argument(std::format("The message style \"{}\" needs durations of zero seconds or more.", name));
        }
    }

    return NavigationRegistry::add(std::move(name), std::make_shared<const MessageStyle>(style), std::move(owner));
}

} // namespace haylen::ui
