#include "3d/physics/ComponentValues3D.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace haylen::physics3d {

float ComponentValues3D::readNumber(std::string_view component, std::string_view property, const core::Json& value) {
    if (!value.is_number() || !std::isfinite(value.get<float>())) {
        throw std::invalid_argument(refusal(component, property, "a finite number"));
    }

    return value.get<float>();
}

bool ComponentValues3D::readBoolean(std::string_view component, std::string_view property, const core::Json& value) {
    if (!value.is_boolean()) {
        throw std::invalid_argument(refusal(component, property, "true or false"));
    }

    return value.get<bool>();
}

math::Vec3 ComponentValues3D::readVector(std::string_view component, std::string_view property, const core::Json& value) {
    const bool numbers = value.is_array() && value.size() == 3 && value[0].is_number() && value[1].is_number() && value[2].is_number();
    const math::Vec3 vector = numbers ? math::Vec3{value[0].get<float>(), value[1].get<float>(), value[2].get<float>()} : math::Vec3{};
    if (!numbers || !vector.isFinite()) {
        throw std::invalid_argument(refusal(component, property, "a vector of three finite numbers"));
    }

    return vector;
}

core::Json ComponentValues3D::write(math::Vec3 value) {
    return {value.x, value.y, value.z};
}

std::string ComponentValues3D::unknown(std::string_view component, std::string_view property) {
    return "A " + std::string(component) + " has no property \"" + std::string(property) + "\".";
}

std::string ComponentValues3D::refusal(std::string_view component, std::string_view property, std::string_view expected) {
    return "The " + std::string(component) + " property \"" + std::string(property) + "\" takes " + std::string(expected) + ".";
}

} // namespace haylen::physics3d
