#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/PrefabContent.hpp"
#include "haylen/nodes/PrefabKinds.hpp"
#include "haylen/nodes/PrefabNode.hpp"

namespace haylen::nodes {

// Turns a checked description into the tree of the nodes that it builds: every node that names a prefab takes the tree of that prefab with the changes that the description makes to it.
class PrefabResolver final {
  public:
    // A description builds at most this many nodes with those of the prefabs that it names, so a small file whose prefabs hold each other many times never fills the memory.
    static constexpr std::size_t kMaxNodes = std::size_t{1} << 18U;

    // Returns the content of a description that `NodeSerializer::validate` accepted, for the asset at the path, or for no asset with an empty one. Throws `std::invalid_argument` naming the node for a prefab of another dimension, a change of a node that its prefab lacks and nodes past the bounds, and as `PrefabKinds::open` does. With a list, the changes of a node that its prefab lacks join it instead.
    [[nodiscard]] static std::shared_ptr<const PrefabContent> resolve(const core::Json& description, std::string path, const PrefabKinds& kinds, std::vector<MissingNode>* lost);

    // Returns the root of an instance of the content with the changes of its overrides, the keys of a description that names a prefab without the prefab, or the root of the content itself when nothing changes. Throws as `resolve` does.
    [[nodiscard]] static std::shared_ptr<const PrefabNode> instantiate(const std::shared_ptr<const PrefabContent>& content, const core::Json& overrides, const PrefabKinds& kinds, std::vector<MissingNode>* lost);

    // Returns the nodes of a description that `NodeSerializer::save` wrote and that names no prefab.
    [[nodiscard]] static PrefabNode read(const core::Json& description);

    // The segment that names the child at the place among the children in the paths of the changes: its name, or `#` with its place from 1 when the name is empty, holds a slash, starts with `#` or belongs to an earlier child.
    [[nodiscard]] static std::string getSegment(const PrefabNode& parent, std::size_t place);

  private:
    // What the changes of an instance do to the children of its nodes, which happens once every path found its node.
    struct Edits {
        std::unordered_map<const PrefabNode*, std::vector<PrefabNode>> added{};
        std::unordered_set<const PrefabNode*> removed{};
    };

    PrefabResolver(Dimension nodesDimension, const PrefabKinds& registry, std::vector<MissingNode>* list) noexcept : dimension(nodesDimension), kinds(registry), missing(list) {}

    [[nodiscard]] PrefabNode makeNode(const core::Json& description, const std::string& path, int level);
    [[nodiscard]] PrefabNode makeInstance(const std::shared_ptr<const PrefabContent>& content, const core::Json& changes, const std::string& path, int level);
    void count(std::size_t added, int deepest, const std::string& path);

    // Gives the node the keys of the changes, component by component and option by option, and keeps the children they add for later.
    void change(PrefabNode& node, const core::Json& changes, const std::string& path, int level, Edits& edits);
    static void mergeComponents(core::Json& components, const core::Json& changes);
    static void applyEdits(PrefabNode& node, Edits& edits);

    // Finds the node of a path under the root, with the levels that it lies under it, or null.
    struct Found {
        PrefabNode* node = nullptr;
        int levels = 0;
    };

    // A node of a prefab that an instance changes, with its path for errors and the keys that change it.
    struct Target {
        Found found{};
        std::string path{};
        const core::Json* keys = nullptr;
    };

    [[nodiscard]] static Found find(PrefabNode& root, std::string_view path);
    [[nodiscard]] static PrefabNode* findChild(PrefabNode& parent, std::string_view segment);
    [[nodiscard]] static std::string_view getName(const PrefabNode& node);

    Dimension dimension;
    const PrefabKinds& kinds;

    // Takes the changes of nodes that their prefabs lack, or null where each one is an error.
    std::vector<MissingNode>* missing;
    std::vector<PrefabContent::Use> uses;
    std::size_t nodeCount = 0;
};

} // namespace haylen::nodes
