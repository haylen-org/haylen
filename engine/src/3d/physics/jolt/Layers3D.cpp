#include "3d/physics/jolt/Layers3D.hpp"

namespace haylen::physics3d::jolt {

Layers3D::Layers3D() = default;

JPH::ObjectLayer Layers3D::getLayer(const CollisionFilter3D& filter, Part part) {
    const Key key{filter.category, filter.mask, filter.group, part};
    const auto found = index.find(key);
    if (found != index.end()) {
        return found->second;
    }

    const auto layer = static_cast<JPH::ObjectLayer>(entries.size());
    entries.push_back({.filter = filter, .part = part});
    index.emplace(key, layer);
    return layer;
}

JPH::uint Layers3D::BroadPhaseLayers::GetNumBroadPhaseLayers() const {
    return kParts;
}

JPH::BroadPhaseLayer Layers3D::BroadPhaseLayers::GetBroadPhaseLayer(JPH::ObjectLayer layer) const {
    return JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(layers.getPart(layer)));
}

bool Layers3D::BroadPhaseFilter::ShouldCollide(JPH::ObjectLayer layer, JPH::BroadPhaseLayer part) const {
    const auto other = static_cast<Part>(part.GetValue());
    switch (layers.getPart(layer)) {
    case Part::Static:
        return other == Part::Moving;
    case Part::Sensor:
    case Part::Soft:
        return other == Part::Static || other == Part::Moving;
    case Part::Moving:
        break;
    }

    return true;
}

bool Layers3D::PairFilter::ShouldCollide(JPH::ObjectLayer first, JPH::ObjectLayer second) const {
    return layers.getFilter(first).canCollide(layers.getFilter(second));
}

} // namespace haylen::physics3d::jolt
