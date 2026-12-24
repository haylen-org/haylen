#include "3d/navigation/NavMeshes3DService.hpp"

#include <format>

#include "3d/navigation/TreeMeshes3D.hpp"
#include "3d/nodes/NodeKeys3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::navigation3d {

NavMesh3DClient NavMeshes3DService::find(std::uint64_t tree, std::string_view name) {
    return lend(*require(tree, name)->mesh);
}

Crowd3DClient NavMeshes3DService::findCrowd(std::uint64_t tree, std::string_view name) {
    return lend(*require(tree, name)->crowd);
}

math::DVec3 NavMeshes3DService::getOrigin(std::uint64_t tree, std::string_view name) {
    return require(tree, name)->origin;
}

std::shared_ptr<const WorldMeshes3D::Place> NavMeshes3DService::require(std::uint64_t tree, std::string_view name) const {
    const std::shared_ptr<nodes3d::NodeTree3D> found = nodes3d::NodeKeys3D::requireTree(getEngine(), tree);
    const std::shared_ptr<const WorldMeshes3D> held = meshes->find(*found);
    std::shared_ptr<const WorldMeshes3D::Place> place = held ? held->find(name) : nullptr;
    if (!place) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The world of the tree {} has no navigation mesh named \"{}\". The app gives it one with \"navigation3d.setMesh\".", tree, name));
    }

    return place;
}

} // namespace haylen::navigation3d
