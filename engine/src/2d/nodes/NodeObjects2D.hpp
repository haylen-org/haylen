#pragma once

#include <span>
#include <vector>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "nodes/NodeObjects.hpp"

namespace haylen::nodes2d {

// Lends the nodes of 2D trees to the component types of plugins as objects of the registered type `Node2D`, whose handles it keeps between calls, so a phase that runs again allocates nothing.
class NodeObjects2D final : public nodes::NodeObjects {
  public:
    // Registers the type `Node2D` in the registry of the engine.
    explicit NodeObjects2D(core::TypeRegistry& types);

    [[nodiscard]] std::span<const HaylenInstance> lend(std::span<const nodes::Node> nodes) override;

  private:
    core::TypeDescriptor::Id type;
    std::vector<Node2D> handles;
    std::vector<HaylenInstance> objects;
};

} // namespace haylen::nodes2d
