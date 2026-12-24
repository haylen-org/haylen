#include "haylen/2d/navigation/Backend2D.hpp"

#include <utility>

#include "haylen/2d/navigation/NavMeshBackend2D.hpp"

namespace haylen::navigation2d {

void Backend2D::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, BakeCallback callback, core::Lifetime owner) const {
    // clang-format off
    jobs.run([backend = shared_from_this(), source = std::move(source), settings] {
        return backend->bake(*source, settings);
    }, std::move(callback), {.owner = std::move(owner)});
    // clang-format on
}

} // namespace haylen::navigation2d
