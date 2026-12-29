#include "haylen/core/EasingRegistry.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/BuiltInName.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::core {

Connection EasingRegistry::add(std::string name, math::EasingCurve curve, Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("An easing curve needs a name.");
    }

    BuiltInName::refuse(name);
    if (curves.isHeld(name)) {
        throw std::invalid_argument(std::format("An easing curve named \"{}\" was already added. Give the curve another name.", name));
    }

    return curves.add(std::move(name), std::move(curve), std::move(owner));
}

math::EasingCurve EasingRegistry::resolve(std::string_view name) const {
    if (name.empty()) {
        return {};
    }

    if (std::optional<math::EasingCurve> curve = find(name)) {
        return *std::move(curve);
    }

    throw std::invalid_argument(std::format("There is no easing curve named \"{}\". Use a standard curve, such as \"quadOut\", or add the curve to the easings first.", name));
}

std::optional<math::EasingCurve> EasingRegistry::find(std::string_view name) const {
    if (const math::EasingCurve* added = curves.find(name)) {
        return *added;
    }

    const std::optional<math::Easing::Type> standard = math::Easing::parse(BuiltInName::read(name).value_or(name));
    return standard ? std::optional(math::EasingCurve(*standard)) : std::nullopt;
}

void EasingRegistry::clear() noexcept {
    curves.clear();
}

} // namespace haylen::core
