#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/PrefabContent.hpp"
#include "haylen/nodes/PrefabKinds.hpp"

namespace haylen::nodes {

class NodeTree;

// The checked description of a subtree of nodes of one dimension, such as a `.prefab` file, which a tree of that dimension instantiates as often as it needs. A description may name other prefabs and models, whose nodes take their place in it the first time that something needs them and again once a file of them changed.
class Prefab final {
  public:
    // Checks a description, of the `.prefab` file at the path or made in code without a path. Throws `std::invalid_argument` for a description that `NodeSerializer::validate` refuses.
    [[nodiscard]] static Prefab parse(core::Json value, std::string path = {});

    [[nodiscard]] const core::Json& getDescription() const noexcept {
        return description;
    }
    [[nodiscard]] Dimension getDimension() const noexcept {
        return dimension;
    }

    // The assets that the description names in `prefab`, as it names them, each once.
    [[nodiscard]] std::vector<std::string> getPrefabs() const;

    // Returns the nodes of the description with those of its prefabs in their places. Throws as `NodeSerializer::load` does for a prefab that does not load or fit, and `std::invalid_argument` for a prefab that holds itself.
    [[nodiscard]] std::shared_ptr<const PrefabContent> getContent(const PrefabKinds& kinds) const;

    // Builds the subtree under the parent, or at the root for an invalid parent, as a node that names this prefab with the keys of the overrides builds it, with the errors of `NodeSerializer::load`.
    Node instantiate(NodeTree& tree, const Node& parent, const core::Json& overrides, const ComponentTypes& types, const PrefabKinds& kinds) const;

    // Takes the description of a file that changed, which the next instances build, while the nodes that stand stay as they are.
    void reload(Prefab changed);

  private:
    static void collectPrefabs(const core::Json& description, std::vector<std::string>& found);

    // Names the file of the prefab in front of what is wrong with it.
    [[nodiscard]] static std::string describe(const std::string& path, const std::string& reason);

    core::Json description;
    std::string file;
    Dimension dimension = Dimension::TwoD;
    mutable std::shared_ptr<const PrefabContent> content;

    // Whether the prefab resolves its nodes now, which a prefab that holds itself asks for again.
    mutable bool resolving = false;
};

} // namespace haylen::nodes
