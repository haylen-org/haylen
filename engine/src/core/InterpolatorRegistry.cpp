#include "haylen/core/InterpolatorRegistry.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::core {

void InterpolatorRegistry::add(std::string name, TweenProperty::Interpolator interpolator, Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("An interpolator needs a name.");
    }

    if (!interpolator) {
        throw std::invalid_argument(std::format("The interpolator \"{}\" needs a function that blends the values.", name));
    }

    if (!interpolators.add(name, std::move(interpolator), std::move(owner))) {
        throw std::invalid_argument(std::format("An interpolator named \"{}\" was already added. Give the interpolator another name.", name));
    }
}

void InterpolatorRegistry::remove(std::string_view name) {
    if (!interpolators.remove(name)) {
        throw std::invalid_argument(std::format("No interpolator named \"{}\" was added.", name));
    }
}

TweenProperty::Interpolator InterpolatorRegistry::resolve(std::string_view name) const {
    const TweenProperty::Interpolator* found = interpolators.find(name);
    if (found == nullptr) {
        throw std::invalid_argument(std::format("There is no interpolator named \"{}\". Add the plugin that provides it, or add the interpolator first.", name));
    }

    return *found;
}

void InterpolatorRegistry::clear() noexcept {
    interpolators.clear();
}

} // namespace haylen::core
