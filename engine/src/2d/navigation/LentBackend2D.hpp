#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/2d/navigation/Backend2D.hpp"
#include "haylen/2d/navigation/Backend2DProvider.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::navigation2d {

// A backend of the engine lent through `haylen.navigation2d.Backends2D`, such as the built-in `delaunay` that a backend of a plugin wraps, whose meshes check every value of the plugin as the meshes of scripts do and rebuild on the job system of the engine.
class LentBackend2D final : public Backend2DProvider {
  public:
    LentBackend2D(std::shared_ptr<const Backend2D> value, core::JobSystem* jobSystem) noexcept : Backend2DProvider(this), backend(std::move(value)), jobs(jobSystem) {}

    [[nodiscard]] std::string_view getName() noexcept override;
    [[nodiscard]] NavigationCapabilities2D getCapabilities() noexcept override;
    [[nodiscard]] NavMesh2DClient bake(const NavGeometry2D& geometry, const BakeSettings2D& settings) override;
    [[nodiscard]] NavMesh2DClient decode(std::span<const std::byte> bytes, std::string_view file) override;

  private:
    std::shared_ptr<const Backend2D> backend;
    core::JobSystem* jobs;
};

} // namespace haylen::navigation2d
