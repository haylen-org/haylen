#include "haylen/3d/nodes/ComponentType3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>

namespace haylen::nodes3d {

const core::TypeDescriptor::Property& ComponentType3D::getProperty(std::string_view name) const {
    const core::TypeDescriptor::Property* property = descriptor.findProperty(name);
    if (property == nullptr) {
        throw std::invalid_argument(std::format("The \"{}\" component has no property \"{}\".", getName(), name));
    }

    return *property;
}

bool ComponentType3D::runsIn(Phase phase) const noexcept {
    const std::span<const Phase> phases = getPhases();
    return std::ranges::find(phases, phase) != phases.end();
}

} // namespace haylen::nodes3d
