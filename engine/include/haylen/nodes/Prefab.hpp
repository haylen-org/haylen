#pragma once

#include "haylen/core/Json.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::nodes {

class NodeTree;

// The checked description of a subtree of nodes of one dimension, such as a `.prefab` file, which a tree of that dimension instantiates as often as it needs.
class Prefab final {
  public:
    // Throws `std::invalid_argument` for a description that `NodeSerializer::validate` refuses.
    [[nodiscard]] static Prefab parse(core::Json value);

    [[nodiscard]] const core::Json& getDescription() const noexcept {
        return description;
    }
    [[nodiscard]] Dimension getDimension() const noexcept {
        return dimension;
    }

    // Builds the subtree under the parent, or at the root for an invalid parent, where the keys of the overrides replace the keys of the root description, such as its `x` and `y`, with the errors of `NodeSerializer::load`.
    Node instantiate(NodeTree& tree, const Node& parent, const core::Json& overrides, const ComponentTypes& types) const;

  private:
    core::Json description;
    Dimension dimension = Dimension::TwoD;
};

} // namespace haylen::nodes
