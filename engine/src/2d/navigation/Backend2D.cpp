#include "haylen/2d/navigation/Backend2D.hpp"

#include <format>
#include <utility>

#include "haylen/2d/navigation/NavMeshBackend2D.hpp"
#include "haylen/core/ContractCapabilities.hpp"

namespace haylen::navigation2d {

NavigationCapabilities2D Backend2D::getCapabilities() const noexcept {
    return {.files = true, .walls = true, .randomPoints = true, .obstacles = true, .links = true, .rebuilds = true, .triangles = true, .crowds = true, .debugDrawing = true};
}

void Backend2D::requireCapability(bool named, std::string_view lacks) const {
    if (!named) {
        core::ContractCapabilities::require(named, std::format("2D navigation backend \"{}\"", getName()), lacks);
    }
}

void Backend2D::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, BakeCallback callback, core::Lifetime owner) const {
    // clang-format off
    jobs.run([backend = shared_from_this(), source = std::move(source), settings] {
        return backend->bake(*source, settings);
    }, std::move(callback), {.owner = std::move(owner)});
    // clang-format on
}

} // namespace haylen::navigation2d
