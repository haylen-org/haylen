#include "haylen/2d/animation/SkeletonModifier2D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace haylen::animation2d {

void SkeletonModifier2D::save(std::vector<float>& values) const {
    values.clear();
}

void SkeletonModifier2D::restore(std::span<const float> values) {
    if (!values.empty()) {
        throw std::invalid_argument("The skeleton modifier keeps nothing between updates, so it takes back no saved values.");
    }
}

void SkeletonModifier2D::setTarget(Target value) {
    const nodes2d::NodePlacement2D& place = value.transform;
    if (!std::isfinite(place.position.x) || !std::isfinite(place.position.y) || !std::isfinite(place.rotation) || !std::isfinite(place.scale.x) || !std::isfinite(place.scale.y)) {
        throw std::invalid_argument("The target of a skeleton modifier needs a finite position, rotation and scale.");
    }

    target = std::move(value);
}

} // namespace haylen::animation2d
