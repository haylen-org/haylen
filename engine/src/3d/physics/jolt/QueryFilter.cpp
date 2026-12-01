#include "3d/physics/jolt/QueryFilter.hpp"

namespace haylen::physics3d::jolt {

bool QueryFilter::ShouldCollide(JPH::ObjectLayer layer) const {
    const Layers::Part part = layers.getPart(layer);
    if (part == Layers::Part::Soft || (!sensors && part == Layers::Part::Sensor)) {
        return false;
    }

    return filter.canFind(layers.getFilter(layer));
}

} // namespace haylen::physics3d::jolt
