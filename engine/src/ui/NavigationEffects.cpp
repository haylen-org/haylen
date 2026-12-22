#include "haylen/ui/NavigationEffects.hpp"

#include <memory>

#include "haylen/core/EnumNames.hpp"
#include "ui/BuiltInNavigationEffect.hpp"

namespace haylen::ui {

// The built-in effects stay for the life of the navigation, under the names of their kinds.
NavigationEffects::NavigationEffects() : NavigationRegistry("navigation effect", "cards.flip", "Use \"slide\", \"fade\", \"rise\", \"none\" or an effect that the app or a plugin added.") {
    for (const auto& [name, kind] : core::EnumNames<BuiltInNavigationEffect::Kind>::kNames) {
        addBuiltIn(name, std::make_shared<BuiltInNavigationEffect>(kind));
    }
}

} // namespace haylen::ui
