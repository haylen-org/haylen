#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/ObjectLayer.h>

#include <cstdint>

#include "3d/physics/jolt/Layers3D.hpp"

namespace haylen::physics3d::jolt {

// The filter of a query of a world, which finds the bodies whose category shares a bit with the mask of the query, as `CollisionFilter3D::canFind` says, sensors only when the query asks for them, and never a soft body.
class QueryFilter3D final : public JPH::ObjectLayerFilter {
  public:
    QueryFilter3D(const Layers3D& bodyLayers, std::uint32_t queryMask, bool findSensors) noexcept : layers(bodyLayers), filter{.mask = queryMask}, sensors(findSensors) {}

    [[nodiscard]] bool ShouldCollide(JPH::ObjectLayer layer) const override;

  private:
    const Layers3D& layers;
    CollisionFilter3D filter;
    bool sensors = false;
};

} // namespace haylen::physics3d::jolt
