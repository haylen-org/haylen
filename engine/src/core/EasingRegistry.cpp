#include "haylen/core/EasingRegistry.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/math/Easing.hpp"

namespace haylen::core {

// The curves whose owners ended leave as a curve is added, so a name that an ended owner held is free again.
void EasingRegistry::add(std::string name, math::EasingCurve curve, Lifetime owner) {
    std::erase_if(curves, [](const auto& entry) { return entry.second.owner.isEnded(); });
    if (name.empty()) {
        throw std::invalid_argument("An easing curve needs a name.");
    }

    if (math::Easing::parse(name).has_value()) {
        throw std::invalid_argument(std::format("The easing curve \"{}\" is a standard curve. Give the curve another name.", name));
    }

    if (curves.contains(name)) {
        throw std::invalid_argument(std::format("An easing curve named \"{}\" was already added. Give the curve another name.", name));
    }

    curves.emplace(std::move(name), Entry{.curve = std::move(curve), .owner = std::move(owner)});
}

void EasingRegistry::remove(std::string_view name) {
    const auto found = curves.find(name);
    if (found == curves.end() || found->second.owner.isEnded()) {
        throw std::invalid_argument(std::format("No easing curve named \"{}\" was added.", name));
    }

    curves.erase(found);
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
    const auto found = curves.find(name);
    if (found == curves.end() || found->second.owner.isEnded()) {
        return nullptr;
    }

    return &found->second.curve;
}

void EasingRegistry::clear() noexcept {
    curves.clear();
}

} // namespace haylen::core
