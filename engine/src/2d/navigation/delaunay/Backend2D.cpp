#include "2d/navigation/delaunay/Backend2D.hpp"

#include <utility>

#include "2d/navigation/delaunay/NavMeshBackend2D.hpp"
#include "2d/navigation/delaunay/NavMeshFile2D.hpp"
#include "2d/navigation/delaunay/NavMeshState2D.hpp"

namespace haylen::navigation2d::delaunay {

std::unique_ptr<navigation2d::NavMeshBackend2D> Backend2D::bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) const {
    return std::make_unique<NavMeshBackend2D>(NavMeshState2D::bake(source, settings));
}

void Backend2D::bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, BakeCallback callback, core::Lifetime owner) const {
    NavMeshState2D::bakeAsync(jobs, std::move(source), settings, std::move(callback), std::move(owner));
}

std::unique_ptr<navigation2d::NavMeshBackend2D> Backend2D::decode(std::span<const std::uint8_t> bytes, std::string_view file) const {
    return std::make_unique<NavMeshBackend2D>(NavMeshState2D::make(NavMeshFile2D::decode(bytes, file)));
}

} // namespace haylen::navigation2d::delaunay
