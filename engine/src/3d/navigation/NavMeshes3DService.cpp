#include "3d/navigation/NavMeshes3DService.hpp"

#include <format>

#include "3d/navigation/ContractTypes3D.hpp"
#include "3d/navigation/TreeMeshes3D.hpp"
#include "haylen/3d/nodes/NodeKeys3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::navigation3d {

NavMesh3DClient NavMeshes3DService::find(std::uint64_t tree, std::string_view name) {
    return lend(*requirePlace(tree, name)->mesh);
}

Crowd3DClient NavMeshes3DService::findCrowd(std::uint64_t tree, std::string_view name) {
    return lend(*requirePlace(tree, name)->crowd);
}

math::DVec3 NavMeshes3DService::getOrigin(std::uint64_t tree, std::string_view name) {
    return requirePlace(tree, name)->origin;
}

void NavMeshes3DService::setMesh(std::uint64_t tree, std::string_view name, NavMesh3DClient mesh, const Crowd3DClient::Options& options, math::DVec3 origin) {
    const std::shared_ptr<nodes::World> world = nodes::NodeKeys::requireWorld(getEngine(), tree, nodes::Dimension::ThreeD);
    if (!mesh.isPresent()) {
        getPlugin().setMesh(*world, nullptr, name);
        return;
    }

    const std::shared_ptr<NavMesh3D> shared = require(mesh);
    core::ContractError::asInvalidResult([&] { getPlugin().setMesh(*world, shared, name, ContractTypes3D::fromContract(options), origin); });
}

std::shared_ptr<const WorldMeshes3D::Place> NavMeshes3DService::requirePlace(std::uint64_t tree, std::string_view name) const {
    const std::shared_ptr<nodes3d::NodeTree3D> found = nodes3d::NodeKeys3D::requireTree(getEngine(), tree);
    const std::shared_ptr<const WorldMeshes3D> held = meshes->find(*found);
    std::shared_ptr<const WorldMeshes3D::Place> place = held ? held->find(name) : nullptr;
    if (!place) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The world of the tree {} has no navigation mesh named \"{}\". The app gives it one with \"navigation3d.setMesh\".", tree, name));
    }

    return place;
}

} // namespace haylen::navigation3d
