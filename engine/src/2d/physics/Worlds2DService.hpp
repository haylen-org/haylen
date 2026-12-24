#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>

#include "2d/physics/ServiceTypes2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/2d/physics/WorldHelper2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "physics/WorldsService.hpp"

namespace haylen::physics2d {

class ContractWorldHelper2D;
class Physics2DPlugin;
class Shapes2DService;

// The provider of `haylen.physics2d.Worlds2D`, which hands plugins the worlds that the plugin `haylen.physics2d` makes as handles, answers what they hold and adds step hooks, listeners and helpers to them. A hook or a helper leaves when it is removed, when its owner ends or when the service stops, and a world that ends runs no hook and reads no helper.
class Worlds2DService final : public physics::WorldsService<ServiceTypes2D> {
  public:
    Worlds2DService(Physics2DPlugin& owner, Shapes2DService& lender) noexcept;
    ~Worlds2DService() override;

    Worlds2DService(const Worlds2DService&) = delete;
    Worlds2DService& operator=(const Worlds2DService&) = delete;

    // Takes the engine and the owners that the helpers are added under, once the engine starts the plugin.
    void start(core::Engine& owner, core::LifetimesClient lifetimes);

    // Removes every hook and helper and forgets the worlds once the plugin stops.
    void stop() noexcept;

    void queryCircle(HaylenHandle world, math::Vec2 center, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override;
    void queryRect(HaylenHandle world, math::Rect2D area, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override;
    void pick(HaylenHandle world, math::Vec2 point, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override;
    [[nodiscard]] HaylenHandle addHelper(HaylenHandle world, WorldHelper2DClient helper, HaylenOwner owner) override;
    void removeHelper(HaylenHandle helper) override;

  private:
    struct Helper {
        std::weak_ptr<PhysicsWorld2D> world;
        std::unique_ptr<ContractWorldHelper2D> helper;
    };

    [[nodiscard]] std::shared_ptr<PhysicsWorld2D> getWorldOfTree(std::uint64_t tree) override;
    [[nodiscard]] std::shared_ptr<const CollisionShape2D> requireShape(HaylenHandle shape) const override;
    void dropHelper(HaylenHandle helper) noexcept;

    Physics2DPlugin& plugin;
    Shapes2DService& shapes;
    std::unique_ptr<core::ContractRegistry<WorldHelper2DClient>> helperEntries;
    std::unordered_map<HaylenHandle, Helper> helpers;
};

} // namespace haylen::physics2d
