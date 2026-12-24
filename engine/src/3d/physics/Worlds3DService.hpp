#pragma once

#include <cstdint>
#include <memory>

#include "3d/physics/ServiceTypes3D.hpp"
#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "physics/WorldsService.hpp"

namespace haylen::physics3d {

class Physics3DPlugin;
class Shapes3DService;

// The provider of `haylen.physics3d.Worlds3D`, which hands plugins the worlds that the plugin `haylen.physics3d` makes as handles, answers what they hold and adds step hooks and listeners to them. A hook leaves when it is removed, when its owner ends or when the service stops, and a world that ends runs no hook.
class Worlds3DService final : public physics::WorldsService<ServiceTypes3D> {
  public:
    Worlds3DService(Physics3DPlugin& owner, Shapes3DService& makers) noexcept;

    void collideShape(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& transform, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) override;
    void querySphere(HaylenHandle world, math::Vec3 center, float radius, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override;
    void queryBox(HaylenHandle world, math::Box3D box, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override;

  private:
    [[nodiscard]] std::shared_ptr<physics3d::PhysicsWorld3D> getWorldOfTree(std::uint64_t tree) override;
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> requireShape(HaylenHandle shape) const override;

    Physics3DPlugin& plugin;
    Shapes3DService& shapes;
};

} // namespace haylen::physics3d
