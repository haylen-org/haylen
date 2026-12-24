#include "haylen/3d/navigation/Backend3D.hpp"

#include <utility>

#include "haylen/3d/navigation/NavMeshBackend3D.hpp"

namespace haylen::navigation3d {

void Backend3D::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry3D> source, const NavMeshSettings3D& settings, BakeCallback callback, core::Lifetime owner) const {
    // clang-format off
    jobs.run([backend = shared_from_this(), source = std::move(source), settings] {
        return backend->bake(*source, settings);
    }, std::move(callback), {.owner = std::move(owner)});
    // clang-format on
}

} // namespace haylen::navigation3d
