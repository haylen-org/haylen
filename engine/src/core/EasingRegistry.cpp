#include "haylen/core/EasingRegistry.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/math/Easing.hpp"

namespace haylen::core {

EasingRegistry::Id EasingRegistry::add(std::string name, math::EasingCurve curve, Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("An easing curve needs a name.");
    }

    if (math::Easing::parse(name).has_value()) {
        throw std::invalid_argument(std::format("The easing curve \"{}\" is a standard curve. Give the curve another name.", name));
    }

    const std::optional<Id> id = curves.add(name, std::move(curve), std::move(owner));
    if (!id) {
        throw std::invalid_argument(std::format("An easing curve named \"{}\" was already added. Give the curve another name.", name));
    }

    return *id;
}

void EasingRegistry::remove(std::string_view name) {
    if (!curves.remove(name)) {
        throw std::invalid_argument(std::format("No easing curve named \"{}\" was added.", name));
    }
}

bool EasingRegistry::remove(Id id) {
    return curves.remove(id);
}

math::EasingCurve EasingRegistry::resolve(std::string_view name) const {
    if (name.empty()) {
        return {};
    }

    if (const std::optional<math::Easing::Type> standard = math::Easing::parse(name)) {
        return math::EasingCurve(*standard);
    }

    if (const math::EasingCurve* added = find(name)) {
        return *added;
    }

    throw std::invalid_argument(std::format("There is no easing curve named \"{}\". Use a standard curve, such as \"quadOut\", or add the curve to the easings first.", name));
}

const math::EasingCurve* EasingRegistry::find(std::string_view name) const noexcept {
    return curves.find(name);
}

void EasingRegistry::clear() noexcept {
    curves.clear();
}

} // namespace haylen::core
