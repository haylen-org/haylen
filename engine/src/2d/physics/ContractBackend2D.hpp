#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "haylen/2d/physics/Backend2D.hpp"
#include "haylen/2d/physics/Backend2DClient.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics2d {

class Shapes2DService;

// A backend that a plugin adds through `haylen.physics2d.Backends2D`, whose simulations reach the plugin through `haylen.physics2d.Simulation2D`.
class ContractBackend2D final : public Backend2D {
  public:
    // Throws `std::invalid_argument` for a backend without a name.
    ContractBackend2D(Backend2DClient backend, Shapes2DService& lender);

    [[nodiscard]] Backend2DClient getClient() const noexcept {
        return client;
    }

    [[nodiscard]] std::string_view getName() const noexcept override;

    // The plugin runs the simulation on the jobs of the engine through `haylen.core.Jobs`, so the job system of the world does not cross. A plugin that answers `invalid` throws `std::invalid_argument`.
    [[nodiscard]] std::unique_ptr<Simulation2D> createSimulation(const WorldSettings2D& settings, core::JobSystem* jobs) override;

  private:
    Backend2DClient client;
    Shapes2DService& shapes;
    std::string name;
};

} // namespace haylen::physics2d
