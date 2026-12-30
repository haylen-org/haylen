#pragma once

#include <memory>
#include <string_view>
#include <utility>

#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/Backend3DProvider.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics3d {

// A backend of the engine lent through `haylen.physics3d.Backends3D`, such as the built-in `jolt` that a backend of a plugin wraps, whose simulations step on the job system of the engine and whose shapes cross as lent objects.
class LentBackend3D final : public Backend3DProvider {
  public:
    LentBackend3D(std::shared_ptr<Backend3D> value, core::JobSystem* jobSystem) noexcept : Backend3DProvider(this), backend(std::move(value)), jobs(jobSystem) {}

    [[nodiscard]] std::string_view getName() noexcept override;
    [[nodiscard]] PhysicsCapabilities3D getCapabilities() noexcept override;
    [[nodiscard]] Simulation3DClient createSimulation(const Simulation3DClient::Settings& options) override;
    [[nodiscard]] Shape3DClient createShape(const Backend3DClient::ShapeSettings& options) override;
    [[nodiscard]] SoftBodyShape3DClient createSoftBodyShape(const Backend3DClient::SoftBodyShapeSettings& options) override;

  private:
    std::shared_ptr<Backend3D> backend;
    core::JobSystem* jobs;
};

} // namespace haylen::physics3d
