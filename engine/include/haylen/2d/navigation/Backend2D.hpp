#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::navigation2d {

class NavMeshBackend2D;

// A backend of 2D navigation: what bakes the navigation meshes of an app from geometry, reads the files that it wrote, and makes the part of each mesh that answers its queries and moves its crowds. The built-in plugin `haylen.navigation2d.delaunay` adds `delaunay`, and a plugin adds a backend of its own through `Navigation2DPlugin::getBackends` or the registry `haylen.navigation2d.Backends2D`. `NavMesh2D` and `Crowd2D` check every value before it reaches the backend, so a backend trusts what it receives.
class Backend2D : public std::enable_shared_from_this<Backend2D> {
  public:
    using BakeCallback = std::function<void(core::Result<std::unique_ptr<NavMeshBackend2D>>)>;

    virtual ~Backend2D() = default;

    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    // Bakes checked settings from geometry that holds polygons, on the calling thread, which may be any thread. Throws `std::invalid_argument` with a sentence for geometry that the backend cannot bake.
    [[nodiscard]] virtual std::unique_ptr<NavMeshBackend2D> bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) const = 0;

    // Bakes on the task pool and calls back on the frame thread with the mesh or the failure. The backend bakes in one job of the task pool unless it spreads the bake over jobs of its own. The end of the owner cancels what has not started and drops the call.
    virtual void bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, BakeCallback callback, core::Lifetime owner = {}) const;

    // Reads the bytes of a file that `NavMeshBackend2D::encode` of this backend wrote. Throws `content::Error` with a sentence that names the file for bytes that are damaged or that another backend or version wrote.
    [[nodiscard]] virtual std::unique_ptr<NavMeshBackend2D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const = 0;
};

} // namespace haylen::navigation2d
