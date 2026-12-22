#include "haylen/ui/NavigationEffects.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/ui/NavigationEffect.hpp"
#include "ui/BuiltInNavigationEffect.hpp"

namespace haylen::ui {

// The built-in effects stay for the life of the navigation, under the names of their kinds.
NavigationEffects::NavigationEffects() {
    for (const auto& [name, kind] : core::EnumNames<BuiltInNavigationEffect::Kind>::kNames) {
        entries.push_back({.name = std::string(name), .effect = std::make_shared<BuiltInNavigationEffect>(kind), .added = std::make_shared<Added>()});
    }
}

void NavigationEffects::Added::setBlocked(bool) {
    throw std::logic_error("A navigation effect cannot be blocked. Disconnect it to remove it.");
}

core::Connection NavigationEffects::add(std::string name, std::shared_ptr<const NavigationEffect> effect, core::Lifetime owner) {
    if (effect == nullptr) {
        throw std::invalid_argument(std::format("The navigation effect \"{}\" needs the object that poses its screens.", name));
    }

    if (name.empty()) {
        throw std::invalid_argument("A navigation effect needs a name, such as \"cards.flip\".");
    }

    auto added = std::make_shared<Added>();
    added->owner = std::move(owner);
    entries.push_back({.name = std::move(name), .effect = std::move(effect), .added = added});
    return core::Connection(added);
}

NavigationEffects::Played NavigationEffects::get(std::string_view name) {
    std::erase_if(entries, [](const Entry& entry) { return !entry.added->isConnected(); });
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
        if (entry->name == name) {
            return {.effect = entry->effect, .entry = core::Connection(entry->added)};
        }
    }

    throw std::invalid_argument(std::format("No navigation effect is named \"{}\". Use \"slide\", \"fade\", \"rise\", \"none\" or an effect that the app or a plugin added.", name));
}

} // namespace haylen::ui
