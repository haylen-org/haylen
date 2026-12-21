#pragma once

#include <span>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "nodes/NodeObjects.hpp"

namespace haylen::nodes3d {

// Lends the nodes of 3D trees to the component types of plugins as objects of the registered type `Node3D`, whose handles it keeps between calls, so a phase that runs again allocates nothing.
class NodeObjects3D final : public nodes::NodeObjects {
  public:
    // Registers the type `Node3D` in the registry of the engine.
    explicit NodeObjects3D(core::TypeRegistry& types);

    [[nodiscard]] std::span<const HaylenInstance> lend(std::span<const nodes::Node> nodes) override;

  private:
    core::TypeDescriptor::Id type;
    std::vector<Node3D> handles;
    std::vector<HaylenInstance> objects;
};

} // namespace haylen::nodes3d
