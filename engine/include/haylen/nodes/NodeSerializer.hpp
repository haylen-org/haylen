#pragma once

#include <array>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::nodes {

class NodeTree;

// Reads and writes subtrees of nodes of either dimension as JSON descriptions, the format of `.prefab` files and of saved subtrees. The root of a description names its `dimension`, 2 or 3, and every node is an object with the keys that every node has, `name`, `enabled`, `tags`, `data`, `components` and `children`, next to the keys of the local state of its dimension, such as `x` and `y` in 2D. The `components` object holds the options of each component by the name of its type, and the components load assets by the package paths of their options.
class NodeSerializer final {
  public:
    // A description nests at most this many levels of nodes, as many as a Lua table of descriptions holds, so the code that walks it never runs out of stack.
    static constexpr int kMaxDepth = 64;

    // Checks the shape of a description and every description under it, and throws `std::invalid_argument` naming the node, by its path of names, and the key at fault, or the node that lies deeper than `kMaxDepth` levels. The keys of the local state and the options of the components are checked as a tree loads the description.
    static void validate(const core::Json& description);

    // Returns the dimension that the root of a description names, which `validate` accepted.
    [[nodiscard]] static Dimension getDimension(const core::Json& description);

    // Builds the nodes of a description and their components under the parent, or at the root for an invalid parent, and returns its root. Throws `std::invalid_argument` for a description of another dimension than the tree, a key that the dimension does not have, a value of another shape, a component type that the registry lacks and an option that a component refuses, and leaves the tree as it was then.
    static Node load(NodeTree& tree, const Node& parent, const core::Json& description, const ComponentTypes& types);

    // Describes a node and its descendants with their components, leaving out the values that equal their defaults. Throws `std::invalid_argument` for descendants deeper than `kMaxDepth` levels, naming the node.
    [[nodiscard]] static core::Json save(const Node& node);

  private:
    static constexpr std::array<std::string_view, 6> kCommonKeys{"name", "enabled", "tags", "data", "components", "children"};

    [[nodiscard]] static std::string describe(std::string_view path, std::string_view key);
    [[nodiscard]] static std::string pathOf(const core::Json& description, const std::string& parent);
    static void validateNode(const core::Json& description, const std::string& path, int depth);
    static void checkNode(const NodeTree& tree, const core::Json& description, const std::string& path, const ComponentTypes& types);
    static void checkComponents(const NodeTree& tree, const core::Json& components, const std::string& path, const ComponentTypes& types);
    static Node loadNode(NodeTree& tree, const Node& parent, const core::Json& description, const ComponentTypes& types);
    [[nodiscard]] static core::Json saveNode(const Node& node, int depth);
};

} // namespace haylen::nodes
