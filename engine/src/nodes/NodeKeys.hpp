#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::nodes {

class NodesPlugin;
class NodeTree;
class World;

// Finds the nodes and the trees that plugins name by their keys.
class NodeKeys final {
  public:
    // Returns the node of the key. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a node that is gone and with `HAYLEN_RESULT_NOT_FOUND` for a key that the tree never gave.
    [[nodiscard]] static Node require(const NodeTree& tree, std::uint64_t key);

    // Returns the node of the key, or an invalid node for 0, which names the root of the tree. Throws as `require` does.
    [[nodiscard]] static Node requireOrRoot(const NodeTree& tree, std::uint64_t key);

    // Returns the plugin that holds the trees. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for an app that leaves it out.
    [[nodiscard]] static NodesPlugin& requirePlugin(const core::Engine& engine);

    // Returns the component type of a name. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a name that no type has.
    [[nodiscard]] static std::shared_ptr<const ComponentType> requireType(NodesPlugin& plugin, std::string_view name);

    // Returns the component of a type that a node of a tree holds. Throws as `requirePlugin`, `requireTree` and `require` do, and `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a node without one.
    [[nodiscard]] static Component requireComponent(const core::Engine& engine, std::uint64_t tree, std::uint64_t node, const std::shared_ptr<const ComponentType>& type);

    // Returns the tree of the key. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a key that no world that lives holds a tree of.
    [[nodiscard]] static std::shared_ptr<NodeTree> requireTree(const NodesPlugin& plugin, std::uint64_t key);

    // Returns the tree of the key in the nodes of the dimension. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a key that no world that lives holds a tree of that dimension of, and for every key in an app without the nodes, whose plugin is null.
    [[nodiscard]] static std::shared_ptr<NodeTree> requireTree(const NodesPlugin* plugin, std::uint64_t key, Dimension dimension);

    // Returns the world that holds the tree of the key in the nodes of the dimension. Throws as `requireTree` does.
    [[nodiscard]] static std::shared_ptr<World> requireWorld(const core::Engine& engine, std::uint64_t key, Dimension dimension);

    // Returns the key of the tree of a dimension of a world, which the world makes the first time it is asked for. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a number that is no dimension.
    [[nodiscard]] static std::uint64_t getTree(World& world, std::uint32_t dimension);
};

} // namespace haylen::nodes
