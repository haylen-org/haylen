#include "2d/physics/ValueValidator2D.hpp"

#include <cmath>
#include <stdexcept>
#include <variant>

namespace haylen::physics2d {

float ValueValidator2D::checkDamping(float value) {
    return checkNotNegative(value, "A physics body needs a finite damping of zero or more.");
}

float ValueValidator2D::checkContinuousThreshold(float value) {
    return checkNotNegative(value, "A physics body needs a finite continuous threshold of zero or more.");
}

float ValueValidator2D::checkSpeed(float value) {
    return checkNotNegative(value, "A physics speed needs to be finite and zero or more.");
}

float ValueValidator2D::checkPositive(float value, const char* message) {
    if (!std::isfinite(value) || value <= 0.0F) {
        throw std::invalid_argument(message);
    }

    return value;
}

float ValueValidator2D::checkNotNegative(float value, const char* message) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument(message);
    }

    return value;
}

void ValueValidator2D::checkSensorChains(const CollisionShape2D* shape, bool sensor) {
    if (shape == nullptr) {
        return;
    }

    if (sensor && shape->getKind() == CollisionShape2D::Kind::Chain) {
        throw std::invalid_argument("A physics chain cannot be a sensor.");
    }

    if (const auto* compound = std::get_if<CollisionShape2D::Compound>(&shape->getGeometry())) {
        for (const CollisionShape2D::Child& child : compound->children) {
            checkSensorChains(child.shape.get(), child.sensor.value_or(sensor));
        }
    }
}

} // namespace haylen::physics2d
