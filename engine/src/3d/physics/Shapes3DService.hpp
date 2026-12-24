#pragma once

#include <memory>

#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/Shapes3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::physics3d {

class Physics3DPlugin;

// The provider of `haylen.physics3d.Shapes3D`, which makes the shapes of plugins with the selected backend of the plugin `haylen.physics3d` and keeps each one until the plugin releases it or its owner ends.
class Shapes3DService final : public Shapes3DProvider {
  public:
    explicit Shapes3DService(const Physics3DPlugin& owner) noexcept : plugin(owner) {}

    // Takes the owners of the kernel, which turn the owners of shapes into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Lets go of every shape once the plugin stops.
    void stop() {
        shapes.clear();
    }

    // Returns the shape of a handle. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released.
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> require(HaylenHandle shape) const;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Backend3DClient::ShapeSettings& options) override;
    [[nodiscard]] Shape3DClient lend(HaylenHandle shape) override;
    void release(HaylenHandle shape) override;

  private:
    const Physics3DPlugin& plugin;
    core::LifetimesService* lifetimes = nullptr;
    core::OwnedEntries<std::shared_ptr<const CollisionShape3D>> shapes{[](const std::shared_ptr<const CollisionShape3D>&) {}};
};

} // namespace haylen::physics3d
