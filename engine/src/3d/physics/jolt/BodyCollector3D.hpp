#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseQuery.h>
#include <Jolt/Physics/Collision/CollidePointResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollector.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <vector>

#include "3d/physics/jolt/Converter3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"

namespace haylen::physics3d::jolt {

// Gathers the bodies of the hits of a point, a shape or the broad phase, which a query takes for the list of bodies it finds. The broad phase takes no filter of bodies, so the collector skips the bodies that the filter ignores.
template <typename Base> class BodyCollector3D final : public Base {
  public:
    BodyCollector3D(const JPH::BodyFilter& bodyFilter, std::vector<Simulation3D::BodyId>& list) noexcept : filter(bodyFilter), bodies(list) {}

    void AddHit(const typename Base::ResultType& result) override {
        const JPH::BodyID body = bodyOf(result);
        if (filter.ShouldCollide(body)) {
            bodies.push_back(Converter3D::fromJoltBody(body));
        }
    }

  private:
    [[nodiscard]] static JPH::BodyID bodyOf(const JPH::BodyID& result) noexcept {
        return result;
    }
    [[nodiscard]] static JPH::BodyID bodyOf(const JPH::CollidePointResult& result) noexcept {
        return result.mBodyID;
    }
    [[nodiscard]] static JPH::BodyID bodyOf(const JPH::CollideShapeResult& result) noexcept {
        return result.mBodyID2;
    }

    const JPH::BodyFilter& filter;
    std::vector<Simulation3D::BodyId>& bodies;
};

} // namespace haylen::physics3d::jolt
