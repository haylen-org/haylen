#include "haylen/ui/PresentationStyles.hpp"

#include <memory>

#include "haylen/core/EnumNames.hpp"
#include "ui/BuiltInPresentationStyle.hpp"

namespace haylen::ui {

// The built-in styles stay for the life of the navigation, under the names of their kinds.
PresentationStyles::PresentationStyles() : NavigationRegistry("presentation style", "panels.side", "Use \"sheet\", \"fullScreen\", \"dialog\", \"drawer\", \"popover\" or a style that the app or a plugin added.") {
    for (const auto& [name, kind] : core::EnumNames<BuiltInPresentationStyle::Kind>::kNames) {
        addBuiltIn(name, std::make_shared<BuiltInPresentationStyle>(kind));
    }
}

} // namespace haylen::ui
