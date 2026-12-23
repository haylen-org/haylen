#include "3d/nodes/MarkerComponent3D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace haylen::nodes3d {

MarkerComponent3D::MarkerComponent3D(core::TypeRegistry& types) : ComponentType(types.add<Settings>()) {}

void MarkerComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("MarkerComponent3D");
    type.defaults();
    type.field<&Settings::size>("size", {.flags = saved, .unit = "meters"});
    type.field<&Settings::color>("color", {.flags = saved});
    type.field<&Settings::label>("label", {.flags = saved});
}

std::unique_ptr<nodes::ComponentPool> MarkerComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

void MarkerComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = Node3D::from(node)});
}

void MarkerComponent3D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void MarkerComponent3D::Pool::apply(std::size_t index) {
    const float size = entries[index].settings.size;
    if (!std::isfinite(size) || size <= 0.0F) {
        throw std::invalid_argument("The size of a marker must be a finite number above 0.");
    }
}

} // namespace haylen::nodes3d
