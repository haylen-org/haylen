#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/PrefabContent.hpp"
#include "haylen/nodes/PrefabNode.hpp"

namespace haylen::nodes {

// Builds the nodes of a resolved description in a tree one step at a time, parents before their children: it checks every node first, then makes one node with its components in each step, or every node of an asset that builds its own, such as a model. The nodes that it made go when a step fails or when the caller cancels it, so a tree never keeps a part of them.
class PrefabLoader final {
  public:
    enum class Root {
        // The root is on or off as its description says from the start.
        AsDescribed,

        // The root stays off until its last descendant is in the tree, so nothing runs or draws a part of the nodes over the frames that a build takes.
        OffUntilComplete,
    };

    // Builds every node of a description of the dimension at once and returns the root. Throws `std::invalid_argument` for a tree of another dimension, and as `advance` does.
    static Node load(NodeTree& tree, const Node& parent, std::shared_ptr<const PrefabNode> description, Dimension dimension, const ComponentTypes& types);

    // Throws `std::invalid_argument` for a description of another dimension than the tree.
    static void requireDimension(const NodeTree& tree, Dimension dimension);

    // Builds under the parent, or at the root of the tree for an invalid one. The types outlive the loader.
    PrefabLoader(std::shared_ptr<NodeTree> owner, const Node& under, std::shared_ptr<const PrefabNode> description, const ComponentTypes& registry, Root rootState);

    // Checks or builds the next node and returns whether every node stands. Throws `std::invalid_argument` naming the node for a key, a value or a component that the tree does not take, and as the components do, and takes the nodes that it made away first.
    bool advance();

    // Takes away the nodes of a build that has not finished.
    void cancel();

    // Returns the root once every node stands.
    [[nodiscard]] const Node& getRoot() const noexcept {
        return root;
    }

  private:
    struct Check {
        const PrefabNode* node = nullptr;
        std::string path{};
    };
    struct Build {
        const PrefabNode* node = nullptr;
        Node parent{};
    };

    // The keys that a node of every dimension takes, besides its children.
    static constexpr std::array<std::string_view, 5> kCommonKeys{"name", "enabled", "tags", "data", "components"};

    // The live nodes that an asset built by their counterparts in its content.
    using Placed = std::unordered_map<const PrefabNode*, Node>;

    [[nodiscard]] bool step();
    void checkNext();
    void checkComponents(const core::Json& components, const std::string& path) const;
    void buildNext();
    void buildNode(const PrefabNode& node, const Node& parent);
    void buildAsset(const PrefabNode& node, const Node& parent);

    // Gives a live node of an asset what its description changes, with its descendants, and queues the children that the description adds.
    void adopt(const PrefabNode& node, const Node& live, const PrefabContent& content, const Placed& placed);
    void changeKeys(const Node& live, const core::Json& keys, const core::Json& built);
    void changeComponents(const Node& live, const core::Json& components, const core::Json& built);
    void queueChildren(const PrefabNode& node, const Node& parent);
    void setRoot(const Node& made);

    // What a live node remembers: its entry in the content that it came from, or in the prefab below it when an instance changed the entry.
    [[nodiscard]] std::shared_ptr<const PrefabNode> getOrigin(const PrefabNode& node) const;

    std::shared_ptr<NodeTree> tree;
    std::shared_ptr<const PrefabNode> plan;
    const ComponentTypes& types;
    Root state;
    std::vector<Check> checks;
    std::vector<Build> builds;
    Node root;
    bool complete = false;
};

} // namespace haylen::nodes
