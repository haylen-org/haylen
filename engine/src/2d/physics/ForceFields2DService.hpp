#pragma once

#include "2d/physics/ServiceTypes2D.hpp"
#include "haylen/2d/physics/ForceField2D.hpp"
#include "haylen/2d/physics/ForceFields2DClient.hpp"
#include "haylen/2d/physics/ForceFields2DProvider.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "physics/WorldParts.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::physics2d {

class Worlds2DService;

// The provider of `haylen.physics2d.ForceFields2D`, through which plugins add force fields to the 2D worlds with the regions that they leave out.
class ForceFields2DService final : public ForceFields2DProvider {
  public:
    explicit ForceFields2DService(Worlds2DService& worldsService) noexcept : worlds(worldsService) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Removes the fields of plugins once the plugin stops.
    void stop() {
        fields.clear();
        engine = nullptr;
    }

    [[nodiscard]] ForceFields2DClient::Options getDefaultOptions() noexcept override;
    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const ForceFields2DClient::Options& options) override;
    void configure(HaylenHandle field, const ForceFields2DClient::Options& options) override;
    [[nodiscard]] ForceFields2DClient::State getState(HaylenHandle field) override;
    void remove(HaylenHandle field) override;

  private:
    [[nodiscard]] static ForceField2D::Options readOptions(PhysicsWorld2D& world, const ForceFields2DClient::Options& options);

    Worlds2DService& worlds;
    core::Engine* engine = nullptr;
    physics::WorldParts<ServiceTypes2D, ForceField2D> fields{"force field"};
};

} // namespace haylen::physics2d
