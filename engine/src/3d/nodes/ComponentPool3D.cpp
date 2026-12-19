#include "haylen/3d/nodes/ComponentPool3D.hpp"

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

namespace haylen::nodes3d {

void ComponentPool3D::copy(std::size_t index, const Node3D& node) {
    std::vector<Value> values;
    for (const core::TypeDescriptor::Property& property : type.getDescriptor().getProperties()) {
        if (property.getFlags().serialize) {
            values.push_back({.property = &property, .value = get(index, property)});
        }
    }

    add(node, values);
}

void ComponentPool3D::requireFinite(const core::TypeDescriptor::Property& property, const core::Variant& value) const {
    const core::Variant::Kind kind = value.getKind();
    const bool number = kind == core::Variant::Kind::Number && !std::isfinite(value.getNumber());
    const bool vector = kind == core::Variant::Kind::Vec3 && !value.getVec3().isFinite();
    if (number || vector) {
        throw std::invalid_argument("The \"" + std::string(type.getName()) + "\" component property \"" + property.getName() + "\" takes finite numbers.");
    }
}

} // namespace haylen::nodes3d
