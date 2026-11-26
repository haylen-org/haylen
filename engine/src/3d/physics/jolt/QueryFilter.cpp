#include "3d/physics/jolt/QueryFilter.hpp"

namespace haylen::physics3d::jolt {

bool QueryFilter::ShouldCollide(JPH::ObjectLayer layer) const {
    if (!sensors && layers.getPart(layer) == Layers::Part::Sensor) {
        return false;
    }

    return filter.canFind(layers.getFilter(layer));
}

} // namespace haylen::physics3d::jolt
