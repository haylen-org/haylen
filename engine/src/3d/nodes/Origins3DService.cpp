#include "3d/nodes/Origins3DService.hpp"

#include <format>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Origins3DClient.hpp"

namespace haylen::nodes3d {

void Origins3DService::start(const core::TypesClient& types, const core::EventsClient& target) {
    shiftedType = nodes::Origins3DClient::OriginShifted::addType(types);
    events = target;
}

void Origins3DService::watch(NodeTree3D& tree, std::uint32_t world) {
    // clang-format off
    tree.originShifted.connect([this, key = tree.getKey(), world](const OriginShift3D& shift) {
        const nodes::Origins3DClient::OriginShifted moved{.tree = key, .world = world, .origin = shift.origin, .offset = shift.offset, .restored = shift.restored, .next = nullptr};
        static_cast<void>(nodes::Origins3DClient::OriginShifted::emit(events, shiftedType, moved, ""));
    }, {.priority = NodeTree3D::kPublishPriority, .once = false, .owner = plugin.getLifetime()});
    // clang-format on
}

math::DVec3 Origins3DService::getOrigin(std::uint64_t tree) {
    return require(tree)->getOrigin();
}

void Origins3DService::shift(std::uint64_t tree, math::DVec3 offset) {
    require(tree)->shiftOrigin(offset);
}

void Origins3DService::follow(std::uint64_t tree, std::uint64_t node, float distance, float step) {
    const std::shared_ptr<NodeTree3D> found = require(tree);
    const Node3D followed = found->findByKey(node);
    if (!followed.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The 3D node tree {} holds no node with the key {}.", tree, node));
    }

    found->followOrigin(followed, {.distance = distance, .step = step});
}

void Origins3DService::unfollow(std::uint64_t tree) {
    require(tree)->stopFollowingOrigin();
}

std::shared_ptr<NodeTree3D> Origins3DService::require(std::uint64_t tree) const {
    std::shared_ptr<NodeTree3D> found;
    // clang-format off
    plugin.forEachTree(false, [&found, tree](nodes::NodeTree& each) {
        if (each.getDimension() == nodes::Dimension::ThreeD && each.getKey() == tree) {
            found = std::static_pointer_cast<NodeTree3D>(each.shared_from_this());
        }
    });
    // clang-format on
    if (!found) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No world of the engine holds a 3D node tree with the key {}.", tree));
    }

    return found;
}

} // namespace haylen::nodes3d
