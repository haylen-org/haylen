#include "haylen/core/InterpolatorRegistry.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::core {

// The interpolators whose owners ended leave as an interpolator is added, so a name that an ended owner held is free again.
void InterpolatorRegistry::add(std::string name, TweenProperty::Interpolator interpolator, Lifetime owner) {
    std::erase_if(interpolators, [](const auto& entry) { return entry.second.owner.isEnded(); });
    if (name.empty()) {
        throw std::invalid_argument("An interpolator needs a name.");
    }

    if (!interpolator) {
        throw std::invalid_argument(std::format("The interpolator \"{}\" needs a function that blends the values.", name));
    }

    if (interpolators.contains(name)) {
        throw std::invalid_argument(std::format("An interpolator named \"{}\" was already added. Give the interpolator another name.", name));
    }

    interpolators.emplace(std::move(name), Entry{.interpolator = std::move(interpolator), .owner = std::move(owner)});
}

void InterpolatorRegistry::remove(std::string_view name) {
    const auto found = interpolators.find(name);
    if (found == interpolators.end() || found->second.owner.isEnded()) {
        throw std::invalid_argument(std::format("No interpolator named \"{}\" was added.", name));
    }

    interpolators.erase(found);
}

TweenProperty::Interpolator InterpolatorRegistry::resolve(std::string_view name) const {
    const auto found = interpolators.find(name);
    if (found == interpolators.end() || found->second.owner.isEnded()) {
        throw std::invalid_argument(std::format("There is no interpolator named \"{}\". Add the plugin that provides it, or add the interpolator first.", name));
    }

    return found->second.interpolator;
}

void InterpolatorRegistry::clear() noexcept {
    interpolators.clear();
}

} // namespace haylen::core
