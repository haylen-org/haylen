#include "3d/navigation/recast/Backend3D.hpp"

#include <utility>

#include "3d/navigation/recast/NavMeshBackend3D.hpp"
#include "3d/navigation/recast/NavMeshFile.hpp"
#include "3d/navigation/recast/NavMeshState.hpp"
#include "3d/navigation/recast/TileAssembler.hpp"
#include "haylen/content/Error.hpp"

namespace haylen::navigation3d::recast {

std::unique_ptr<navigation3d::NavMeshBackend3D> Backend3D::bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings) const {
    return std::make_unique<NavMeshBackend3D>(NavMeshState::bake(source, settings));
}

void Backend3D::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry3D> source, const NavMeshSettings3D& settings, BakeCallback callback, core::Lifetime owner) const {
    NavMeshState::bakeAsync(jobs, std::move(source), settings, std::move(callback), std::move(owner));
}

std::unique_ptr<navigation3d::NavMeshBackend3D> Backend3D::decode(std::span<const std::uint8_t> bytes, std::string_view file) const {
    const NavMeshFile::Contents contents = NavMeshFile::decode(bytes, file);
    try {
        return std::make_unique<NavMeshBackend3D>(NavMeshState::make(contents));
    } catch (const TileAssembler::DamagedLayer&) {
        throw content::Error(content::Error::Code::UnsupportedFormat, NavMeshFile::describeDamage(file));
    }
}

} // namespace haylen::navigation3d::recast
