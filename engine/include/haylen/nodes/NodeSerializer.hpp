#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/PrefabKinds.hpp"
#include "haylen/nodes/PrefabNode.hpp"

namespace haylen::nodes {

class NodeTree;
class PrefabContent;

// Reads and writes subtrees of nodes of either dimension as JSON descriptions, the format of `.prefab` files and of saved subtrees. The root of a description names its `dimension`, 2 or 3, and every node is an object with the keys that every node has, `name`, `enabled`, `tags`, `data`, `components` and `children`, next to the keys of the local state of its dimension, such as `x` and `y` in 2D. The `components` object holds the options of each component by the name of its type, and the components load assets by the package paths of their options.
//
// A node with the key `prefab` is an instance of the asset that it names, a `.prefab` file or an asset of another kind of `PrefabKinds`, such as a model, with the `prefabOptions` of that kind. Its other keys change the root of the prefab: the options of its components merge one by one, a component of `false` goes, its `children` join those of the prefab and every other key replaces. The object `nodes` changes the nodes below the root the same way, by the path of their names from the root, such as `turret/barrel`, where `#2` names the second child of its parent for a child without a name of its own, and takes away the node of a path that holds `false`, a value that reaches Lua and comes back.
class NodeSerializer final {
  public:
    // A description nests at most this many levels of nodes with those of its prefabs, as many as a Lua table of descriptions holds, so the code that walks it never runs out of stack.
    static constexpr int kMaxDepth = 64;

    // Checks the shape of a description and every description under it, and throws `std::invalid_argument` naming the node, by its path of names, and the key at fault, or the node that lies deeper than `kMaxDepth` levels. The prefabs, the keys of the local state and the options of the components are checked as a tree loads the description.
    static void validate(const core::Json& description);

    // Checks the shape of the changes that an instance makes to its prefab, the keys of a description that names a prefab without `prefab` and `prefabOptions`, as `validate` does.
    static void validateOverrides(const core::Json& overrides);

    // Returns the dimension that the root of a description names, which `validate` accepted.
    [[nodiscard]] static Dimension getDimension(const core::Json& description);

    // Builds the nodes of a description and their components under the parent, or at the root for an invalid parent, and returns its root. Throws `std::invalid_argument` for a description of another dimension than the tree, a prefab that does not fit, a key that the dimension does not have, a value of another shape, a component type that the registry lacks and an option that a component refuses, and `assets::LoadError` for a prefab that does not load, and leaves the tree as it was then. With a listener, a change of the description whose node a prefab lacks is no mistake: the listener hears of it and the build goes on without it, so a save from before an update of the app still loads, while the files of the prefabs keep the error.
    static Node load(NodeTree& tree, const Node& parent, const core::Json& description, const ComponentTypes& types, const PrefabKinds& kinds, const MissingNode::Listener& onMissing = {});

    // Describes a node and its descendants with their components, leaving out the values that equal their defaults. A node that is the root of an instance of a prefab names the prefab, with what the nodes of the instance changed since the prefab built them: the changed keys of each node, the nodes that went as `false` and the nodes that joined as `children`, which come after those of the prefab. Throws `std::invalid_argument` for descendants deeper than `kMaxDepth` levels, naming the node.
    [[nodiscard]] static core::Json save(const Node& node);

  private:
    // Where a node of an instance stands in the tree of its prefab, which names it in the changes of the instance.
    struct Step {
        const PrefabNode* parent = nullptr;
        std::size_t place = 0;
    };

    static void validateNode(const core::Json& description, const std::string& path, int depth);
    static void validateKeys(const core::Json& description, const std::string& path, int depth);
    static void validateChanges(const core::Json& nodes, const std::string& path, int depth);
    [[nodiscard]] static core::Json saveNode(const Node& node, int depth);
    [[nodiscard]] static core::Json saveInstance(const Node& node, const PrefabContent& content, int depth);

    // Writes what the node holds besides its children and differs from the keys of the base, whose missing keys stand for their defaults.
    [[nodiscard]] static core::Json saveKeys(const Node& node, const core::Json& base);
    static void saveComponents(const Node& node, const core::Json& base, core::Json& description);

    // Writes the changes of the children of a node of an instance into `nodes`, and returns the children that the prefab does not have.
    [[nodiscard]] static core::Json saveChildren(const Node& node, const PrefabNode& entry, const PrefabContent& content, std::vector<Step>& steps, int depth, core::Json& nodes);
    [[nodiscard]] static std::string joinSteps(const std::vector<Step>& steps);
};

} // namespace haylen::nodes
