#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"
#include "haylen/core/PluginCalls.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics3d {

// A backend that a plugin adds through `haylen.physics3d.Backends3D`, whose simulations reach the plugin through `haylen.physics3d.Simulation3D` and whose shapes keep the settings the engine made them of.
class ContractBackend3D final : public Backend3D {
  public:
    // Throws `std::invalid_argument` for a backend without a name, and for one whose templates of soft bodies do not match its capabilities.
    explicit ContractBackend3D(Backend3DClient backend);

    [[nodiscard]] Backend3DClient getClient() const noexcept {
        return client;
    }

    [[nodiscard]] std::string_view getName() const noexcept override;
    [[nodiscard]] PhysicsCapabilities3D getCapabilities() const noexcept override;

    // The plugin runs the simulation on the jobs of the engine through `haylen.core.Jobs`, so the job system of the world does not cross. A plugin that answers `invalid` throws `std::invalid_argument`, and a simulation whose functions do not match the capabilities of the backend throws `core::ContractError` with what to change.
    [[nodiscard]] std::unique_ptr<Simulation3D> createSimulation(const WorldSettings3D& settings, core::JobSystem* jobs) override;

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  protected:
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> buildShape(const CollisionShape3D::Settings& settings) const override;
    [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> buildSoftBodyShape(const SoftBodyShape3D::Settings& settings) const override;

  private:
    // Takes a simulation that the plugin made, inside the call that made it, and releases one that it refuses.
    [[nodiscard]] std::unique_ptr<Simulation3D> hold(Simulation3DClient simulation) const;

    Backend3DClient client;
    std::shared_ptr<core::PluginCalls> calls = std::make_shared<core::PluginCalls>("The 3D physics backend of a plugin");
    std::string name;
    std::string described;
    PhysicsCapabilities3D capabilities;
};

} // namespace haylen::physics3d
