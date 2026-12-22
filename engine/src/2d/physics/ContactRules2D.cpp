#include "haylen/2d/physics/ContactRules2D.hpp"

#include <cmath>
#include <cstddef>
#include <format>
#include <stdexcept>

namespace haylen::physics2d {

void ContactRules2D::validate() const {
    for (std::size_t index = 0; index < ignoredCategories.size(); ++index) {
        const IgnoredCategories& rule = ignoredCategories[index];
        if (rule.first == 0 || rule.second == 0) {
            throw std::invalid_argument(std::format("The ignored pair {} of the contact rules of a 2D physics world needs a category on each side.", index + 1));
        }
    }

    for (std::size_t index = 0; index < ignoredGroups.size(); ++index) {
        const IgnoredGroups& rule = ignoredGroups[index];
        if (rule.first == 0 || rule.second == 0) {
            throw std::invalid_argument(std::format("The ignored groups {} of the contact rules of a 2D physics world need a group other than 0 on each side.", index + 1));
        }
    }

    for (std::size_t index = 0; index < materials.size(); ++index) {
        const Material& rule = materials[index];
        if (rule.first == 0 || rule.second == 0) {
            throw std::invalid_argument(std::format("The material {} of the contact rules of a 2D physics world needs a category on each side.", index + 1));
        }

        if (!rule.friction && !rule.restitution) {
            throw std::invalid_argument(std::format("The material {} of the contact rules of a 2D physics world gives neither a friction nor a restitution.", index + 1));
        }

        const bool friction = !rule.friction || (std::isfinite(*rule.friction) && *rule.friction >= 0.0F);
        const bool restitution = !rule.restitution || (std::isfinite(*rule.restitution) && *rule.restitution >= 0.0F);
        if (!friction || !restitution) {
            throw std::invalid_argument(std::format("The material {} of the contact rules of a 2D physics world needs a finite friction and restitution of zero or more.", index + 1));
        }
    }
}

bool ContactRules2D::ignores(const CollisionFilter2D& first, const CollisionFilter2D& second) const noexcept {
    for (const IgnoredCategories& rule : ignoredCategories) {
        if (matches(first.category, second.category, rule.first, rule.second)) {
            return true;
        }
    }

    for (const IgnoredGroups& rule : ignoredGroups) {
        const bool forward = first.group == rule.first && second.group == rule.second;
        const bool backward = first.group == rule.second && second.group == rule.first;
        if (forward || backward) {
            return true;
        }
    }

    return false;
}

void ContactRules2D::adjust(const CollisionFilter2D& first, const CollisionFilter2D& second, ContactListener2D::Settings& settings) const noexcept {
    for (const Material& rule : materials) {
        if (!matches(first.category, second.category, rule.first, rule.second)) {
            continue;
        }

        settings.friction = rule.friction.value_or(settings.friction);
        settings.restitution = rule.restitution.value_or(settings.restitution);
    }
}

bool ContactRules2D::matches(std::uint32_t first, std::uint32_t second, std::uint32_t one, std::uint32_t other) noexcept {
    const bool forward = (first & one) != 0 && (second & other) != 0;
    const bool backward = (first & other) != 0 && (second & one) != 0;
    return forward || backward;
}

} // namespace haylen::physics2d
