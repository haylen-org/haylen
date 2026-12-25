#include "2d/navigation/NavMeshes2DService.hpp"

#include <format>

#include "2d/navigation/ContractTypes2D.hpp"
#include "2d/navigation/TreeMeshes2D.hpp"
#include "haylen/2d/nodes/NodeKeys2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::navigation2d {

NavMesh2DClient NavMeshes2DService::find(std::uint64_t tree, std::string_view name) {
    return lend(*requirePlace(tree, name)->mesh);
}

Crowd2DClient NavMeshes2DService::findCrowd(std::uint64_t tree, std::string_view name) {
    return lend(*requirePlace(tree, name)->crowd);
}

void NavMeshes2DService::setMesh(std::uint64_t tree, std::string_view name, NavMesh2DClient mesh, const Crowd2DClient::Options& options) {
    const std::shared_ptr<nodes::World> world = nodes::NodeKeys::requireWorld(getEngine(), tree, nodes::Dimension::TwoD);
    if (!mesh.isPresent()) {
        getPlugin().setMesh(*world, nullptr, name);
        return;
    }

    const std::shared_ptr<NavMesh2D> shared = require(mesh);
    core::ContractError::asInvalidResult([&] { getPlugin().setMesh(*world, shared, name, ContractTypes2D::fromContract(options)); });
}

std::shared_ptr<const WorldMeshes2D::Place> NavMeshes2DService::requirePlace(std::uint64_t tree, std::string_view name) const {
    const std::shared_ptr<nodes2d::NodeTree2D> found = nodes2d::NodeKeys2D::requireTree(getEngine(), tree);
    const std::shared_ptr<const WorldMeshes2D> held = meshes->find(*found);
    std::shared_ptr<const WorldMeshes2D::Place> place = held ? held->find(name) : nullptr;
    if (!place) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The world of the tree {} has no navigation mesh named \"{}\". The app gives it one with \"navigation2d.setMesh\".", tree, name));
    }

    return place;
}

} // namespace haylen::navigation2d
