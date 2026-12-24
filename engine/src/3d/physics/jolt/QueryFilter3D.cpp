#include "3d/physics/jolt/QueryFilter3D.hpp"

namespace haylen::physics3d::jolt {

bool QueryFilter3D::ShouldCollide(JPH::ObjectLayer layer) const {
    const Layers3D::Part part = layers.getPart(layer);
    if (part == Layers3D::Part::Soft || (!sensors && part == Layers3D::Part::Sensor)) {
        return false;
    }

    return filter.canFind(layers.getFilter(layer));
}

} // namespace haylen::physics3d::jolt
