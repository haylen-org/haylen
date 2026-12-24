#include "2d/physics/ValueValidator2D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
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

float ValueValidator2D::checkBody(std::string_view what, float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument(std::format("The {} of a 2D body must be a finite number.", what));
    }

    return value;
}

math::Vec2 ValueValidator2D::checkBody(std::string_view what, math::Vec2 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument(std::format("The {} of a 2D body must be a vector of two finite numbers.", what));
    }

    return value;
}

const Body2D::Transform& ValueValidator2D::checkTransform(const Body2D::Transform& value) {
    checkBody("position", value.position);
    checkBody("rotation", value.rotation);
    return value;
}

void ValueValidator2D::checkPush(std::string_view what, math::Vec2 value, const std::optional<math::Vec2>& point) {
    checkBody(what, value);
    if (point) {
        checkBody("point of a push", *point);
    }
}

void ValueValidator2D::checkFinite(std::initializer_list<float> values, const char* message) {
    for (const float value : values) {
        checkFinite(value, message);
    }
}

float ValueValidator2D::checkFinite(float value, const char* message) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument(message);
    }

    return value;
}

math::Vec2 ValueValidator2D::checkFinite(math::Vec2 value, const char* message) {
    if (!value.isFinite()) {
        throw std::invalid_argument(message);
    }

    return value;
}

float ValueValidator2D::clampControl(float value, float lowest) {
    return std::clamp(checkFinite(value, "The controls of a vehicle must be finite numbers."), lowest, 1.0F);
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
