#include "haylen/nodes/NodeKeys.hpp"

#include <format>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::nodes {

Node NodeKeys::require(const NodeTree& tree, std::uint64_t key) {
    Node node = tree.findByKey(key);
    if (node.isValid()) {
        return node;
    }

    if (tree.isGone(key)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The node {} of the tree {} was destroyed. Forget its key, or listen to its event \"destroyed\" to hear when it goes.", key, tree.getKey()));
    }

    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The tree {} never held a node with the key {}. Use a key that the tree gave.", tree.getKey(), key));
}

Node NodeKeys::requireOrRoot(const NodeTree& tree, std::uint64_t key) {
    return key == 0 ? Node{} : require(tree, key);
}

NodesPlugin& NodeKeys::requirePlugin(const core::Engine& engine) {
    NodesPlugin* const plugin = engine.findService<NodesPlugin>();
    if (plugin == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The app leaves out the plugin \"haylen.nodes\", which holds the trees. Keep it in the \"engine\" section of \"haylen.json\".");
    }

    return *plugin;
}

std::shared_ptr<const ComponentType> NodeKeys::requireType(NodesPlugin& plugin, std::string_view name) {
    std::shared_ptr<const ComponentType> type = plugin.getComponentTypes().find(name);
    if (!type) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No component type is named \"{}\". Add it with \"haylen.nodes.ComponentTypes\", or use a plugin set that holds the plugin of the type.", name));
    }

    return type;
}

Component NodeKeys::requireComponent(const core::Engine& engine, std::uint64_t tree, std::uint64_t node, const std::shared_ptr<const ComponentType>& type) {
    const std::shared_ptr<NodeTree> found = requireTree(requirePlugin(engine), tree);
    Component component = require(*found, node).findComponent(type);
    if (!component.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The node {} holds no component of the type \"{}\". Add one to it first.", node, type->getName()));
    }

    return component;
}

std::shared_ptr<NodeTree> NodeKeys::requireTree(const NodesPlugin& plugin, std::uint64_t key) {
    std::shared_ptr<NodeTree> tree = plugin.findTree(key);
    if (!tree) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No world of the engine holds a node tree with the key {}. Ask the world or the scene for the key of its tree, which ends with the world.", key));
    }

    return tree;
}

std::shared_ptr<NodeTree> NodeKeys::requireTree(const NodesPlugin* plugin, std::uint64_t key, Dimension dimension) {
    std::shared_ptr<NodeTree> tree = plugin == nullptr ? nullptr : plugin->findTree(key);
    if (!tree || tree->getDimension() != dimension) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No world of the engine holds a {}D node tree with the key {}.", static_cast<std::uint32_t>(dimension), key));
    }

    return tree;
}

std::shared_ptr<World> NodeKeys::requireWorld(const core::Engine& engine, std::uint64_t key, Dimension dimension) {
    auto* plugin = engine.findService<NodesPlugin>();
    const std::shared_ptr<const NodeTree> wanted = requireTree(plugin, key, dimension);
    std::shared_ptr<World> holder;
    // clang-format off
    plugin->forEachWorld([&wanted, &holder, dimension](World& world) {
        if (world.findTree(dimension) == wanted) {
            holder = world.shared_from_this();
        }
    });
    // clang-format on
    return holder;
}

std::uint64_t NodeKeys::getTree(World& world, std::uint32_t dimension) {
    for (const Dimension known : World::kDimensions) {
        if (dimension == static_cast<std::uint32_t>(known)) {
            return world.getTree(known)->getKey();
        }
    }

    throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A world has no nodes of the dimension {}. Use 2 or 3.", dimension));
}

} // namespace haylen::nodes
