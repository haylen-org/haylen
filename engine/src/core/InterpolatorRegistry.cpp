#include "haylen/core/InterpolatorRegistry.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

namespace haylen::core {

InterpolatorRegistry::Id InterpolatorRegistry::add(std::string name, TweenProperty::Interpolator interpolator, Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("An interpolator needs a name.");
    }

    if (!interpolator) {
        throw std::invalid_argument(std::format("The interpolator \"{}\" needs a function that blends the values.", name));
    }

    const std::optional<Id> id = interpolators.add(name, std::move(interpolator), std::move(owner));
    if (!id) {
        throw std::invalid_argument(std::format("An interpolator named \"{}\" was already added. Give the interpolator another name.", name));
    }

    return *id;
}

void InterpolatorRegistry::remove(std::string_view name) {
    if (!interpolators.remove(name)) {
        throw std::invalid_argument(std::format("No interpolator named \"{}\" was added.", name));
    }
}

bool InterpolatorRegistry::remove(Id id) {
    return interpolators.remove(id);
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
