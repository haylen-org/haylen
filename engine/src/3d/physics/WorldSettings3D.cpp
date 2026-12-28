#include "haylen/3d/physics/WorldSettings3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>

#include "haylen/3d/physics/CollisionCategories3D.hpp"
#include "haylen/core/SimilarName.hpp"

namespace haylen::physics3d {

// Friction acts through the impulses of the velocity step before, so a world solves velocities at least twice in each step.
template <typename Visit> void WorldSettings3D::visitRanges(Visit visit) {
    constexpr float kLongest = 1.0e6F;
    visit("collisionSteps", &WorldSettings3D::collisionSteps, 1, kMaxSteps);
    visit("velocitySteps", &WorldSettings3D::velocitySteps, 2, kMaxSteps);
    visit("positionSteps", &WorldSettings3D::positionSteps, 0, kMaxSteps);
    visit("timeBeforeSleep", &WorldSettings3D::timeBeforeSleep, 0.0F, kLongest);
    visit("sleepVelocity", &WorldSettings3D::sleepVelocity, 0.0F, kLongest);
    visit("speculativeContactDistance", &WorldSettings3D::speculativeContactDistance, 0.0F, kLongest);
    visit("penetrationSlop", &WorldSettings3D::penetrationSlop, 0.0F, kLongest);
    visit("restitutionThreshold", &WorldSettings3D::restitutionThreshold, 0.0F, kLongest);
    visit("hitThreshold", &WorldSettings3D::hitThreshold, 0.0F, kLongest);
    visit("maxBodies", &WorldSettings3D::maxBodies, 1, kMaxCount);
    visit("maxBodyPairs", &WorldSettings3D::maxBodyPairs, 1, kMaxCount);
    visit("maxContactConstraints", &WorldSettings3D::maxContactConstraints, 1, kMaxCount);
    visit("threads", &WorldSettings3D::threads, 1, kMaxThreads);
}

void WorldSettings3D::readSection(const core::JsonReader& section) {
    section.requireObject();
    for (const auto& [key, value] : section.getValue().items()) {
        if (std::ranges::find(kKeys, key) == kKeys.end() && key != CollisionCategories3D::kKey && key != kBackendKey) {
            core::SimilarName similar(key, kKeys);
            similar.offer(CollisionCategories3D::kKey);
            similar.offer(kBackendKey);
            section.failUnknownKey(key, similar);
        }
    }

    section.readInto("gravity", gravity);
    section.readInto("sleepEnabled", sleepEnabled);
    section.readInto("interpolate", interpolate);
    section.readInto("enhancedInternalEdgeRemoval", enhancedInternalEdgeRemoval);

    // clang-format off
    visitRanges([this, &section]<typename Number>(std::string_view key, Number WorldSettings3D::* setting, Number lowest, Number highest) {
        const std::optional<core::JsonReader> found = section.find(key);
        if (!found) {
            return;
        }

        const Number number = found->read<Number>();
        if (number < lowest || number > highest) {
            found->fail(std::format("a {} from {} to {:.10g}", std::is_integral_v<Number> ? "whole number" : "number", lowest, static_cast<double>(highest)));
        }

        this->*setting = number;
    });
    // clang-format on
}

void WorldSettings3D::validate() const {
    if (!std::isfinite(gravity.x) || !std::isfinite(gravity.y) || !std::isfinite(gravity.z)) {
        throw std::invalid_argument("The value of \"gravity\" must be a vector of three finite numbers.");
    }

    // clang-format off
    visitRanges([this]<typename Number>(std::string_view key, Number WorldSettings3D::* setting, Number lowest, Number highest) {
        const Number number = this->*setting;
        if (!(number >= lowest && number <= highest)) {
            throw std::invalid_argument(std::format("The value of \"{}\" must be from {} to {:.10g}.", key, lowest, static_cast<double>(highest)));
        }
    });
    // clang-format on
}

} // namespace haylen::physics3d
