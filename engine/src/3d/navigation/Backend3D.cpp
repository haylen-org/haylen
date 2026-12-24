#include "haylen/3d/navigation/Backend3D.hpp"

#include <format>
#include <utility>

#include "haylen/3d/navigation/NavMeshBackend3D.hpp"
#include "haylen/core/ContractCapabilities.hpp"

namespace haylen::navigation3d {

NavigationCapabilities3D Backend3D::getCapabilities() const noexcept {
    return {.files = true, .walls = true, .randomPoints = true, .obstacles = true, .links = true, .rebuilds = true, .triangles = true, .crowds = true, .debugDrawing = true};
}

void Backend3D::requireCapability(bool named, std::string_view lacks) const {
    if (!named) {
        core::ContractCapabilities::require(named, std::format("3D navigation backend \"{}\"", getName()), lacks);
    }
}

void Backend3D::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry3D> source, const NavMeshSettings3D& settings, BakeCallback callback, core::Lifetime owner) const {
    // clang-format off
    jobs.run([backend = shared_from_this(), source = std::move(source), settings] {
        return backend->bake(*source, settings);
    }, std::move(callback), {.owner = std::move(owner)});
    // clang-format on
}

} // namespace haylen::navigation3d
