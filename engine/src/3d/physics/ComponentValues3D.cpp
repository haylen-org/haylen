#include "3d/physics/ComponentValues3D.hpp"

#include <cmath>
#include <stdexcept>

namespace haylen::physics3d {

void ComponentValues3D::requireFinite(std::string_view component, std::string_view property, float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument(refusal(component, property, "a finite number"));
    }
}

void ComponentValues3D::requireFinite(std::string_view component, std::string_view property, math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument(refusal(component, property, "a vector of three finite numbers"));
    }
}

void ComponentValues3D::requireFinite(std::string_view component, std::string_view property, std::span<const math::Vec2> points) {
    for (const math::Vec2 point : points) {
        if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
            throw std::invalid_argument(refusal(component, property, "a curve of points of finite numbers"));
        }
    }
}

std::string ComponentValues3D::refusal(std::string_view component, std::string_view property, std::string_view expected) {
    return "The property \"" + std::string(property) + "\" of the \"" + std::string(component) + "\" component takes " + std::string(expected) + ".";
}

} // namespace haylen::physics3d
