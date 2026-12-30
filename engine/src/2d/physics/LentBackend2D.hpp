#pragma once

#include <memory>
#include <string_view>
#include <utility>

#include "haylen/2d/physics/Backend2D.hpp"
#include "haylen/2d/physics/Backend2DProvider.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics2d {

class Shapes2DService;

// A backend of the engine lent through `haylen.physics2d.Backends2D`, such as the built-in `box2d` that a backend of a plugin wraps, whose simulations step on the job system of the engine.
class LentBackend2D final : public Backend2DProvider {
  public:
    LentBackend2D(std::shared_ptr<Backend2D> value, Shapes2DService& lender, core::JobSystem* jobSystem) noexcept : backend(std::move(value)), shapes(lender), jobs(jobSystem) {}

    [[nodiscard]] std::string_view getName() noexcept override;
    [[nodiscard]] PhysicsCapabilities2D getCapabilities() noexcept override;
    [[nodiscard]] Simulation2DClient createSimulation(const Simulation2DClient::Settings& options) override;

  private:
    std::shared_ptr<Backend2D> backend;
    Shapes2DService& shapes;
    core::JobSystem* jobs;
};

} // namespace haylen::physics2d
