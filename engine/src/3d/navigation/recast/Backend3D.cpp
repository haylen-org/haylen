#include "3d/navigation/recast/Backend3D.hpp"

#include <utility>

#include "3d/navigation/recast/NavMeshBackend3D.hpp"
#include "3d/navigation/recast/NavMeshFile3D.hpp"
#include "3d/navigation/recast/NavMeshState3D.hpp"
#include "3d/navigation/recast/TileAssembler3D.hpp"
#include "haylen/content/Error.hpp"

namespace haylen::navigation3d::recast {

std::unique_ptr<navigation3d::NavMeshBackend3D> Backend3D::bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings) const {
    return std::make_unique<NavMeshBackend3D>(NavMeshState3D::bake(source, settings));
}

void Backend3D::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry3D> source, const NavMeshSettings3D& settings, BakeCallback callback, core::Lifetime owner) const {
    NavMeshState3D::bakeAsync(jobs, std::move(source), settings, std::move(callback), std::move(owner));
}

std::unique_ptr<navigation3d::NavMeshBackend3D> Backend3D::decode(std::span<const std::uint8_t> bytes, std::string_view file) const {
    const NavMeshFile3D::Contents contents = NavMeshFile3D::decode(bytes, file);
    try {
        return std::make_unique<NavMeshBackend3D>(NavMeshState3D::make(contents));
    } catch (const TileAssembler3D::DamagedLayer&) {
        throw content::Error(content::Error::Code::UnsupportedFormat, NavMeshFile3D::describeDamage(file));
    }
}

} // namespace haylen::navigation3d::recast
