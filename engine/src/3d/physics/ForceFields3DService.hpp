#pragma once

#include "3d/physics/ServiceTypes3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/ForceFields3DClient.hpp"
#include "haylen/3d/physics/ForceFields3DProvider.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "physics/WorldParts.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::physics3d {

class Worlds3DService;

// The provider of `haylen.physics3d.ForceFields3D`, through which plugins add force fields to the 3D worlds with the regions that they leave out.
class ForceFields3DService final : public ForceFields3DProvider {
  public:
    explicit ForceFields3DService(Worlds3DService& worldsService) noexcept : worlds(worldsService) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Removes the fields of plugins once the plugin stops.
    void stop() {
        fields.clear();
        engine = nullptr;
    }

    [[nodiscard]] ForceFields3DClient::Options getDefaultOptions() noexcept override;
    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const ForceFields3DClient::Options& options) override;
    void configure(HaylenHandle field, const ForceFields3DClient::Options& options) override;
    [[nodiscard]] ForceFields3DClient::State getState(HaylenHandle field) override;
    void remove(HaylenHandle field) override;

  private:
    [[nodiscard]] static ForceField3D::Options readOptions(PhysicsWorld3D& world, const ForceFields3DClient::Options& options);

    Worlds3DService& worlds;
    core::Engine* engine = nullptr;
    physics::WorldParts<ServiceTypes3D, ForceField3D> fields{"force field"};
};

} // namespace haylen::physics3d
