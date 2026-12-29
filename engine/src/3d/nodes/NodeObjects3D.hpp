#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "nodes/NodeObjects.hpp"

namespace haylen::nodes3d {

// Hands the nodes of 3D trees to plugins as objects of the registered type `Node3D` and moves many of them at once, with handles that it keeps between calls, so a phase or a call that runs again allocates nothing.
class NodeObjects3D final : public nodes::NodeObjects {
  public:
    // Registers the type `Node3D` in the registry of the engine.
    explicit NodeObjects3D(core::TypeRegistry& types);

    nodes::Node add(nodes::NodeTree& tree, const nodes::Node& parent, std::string_view name) override;
    [[nodiscard]] std::span<const HaylenInstance> lend(std::span<const nodes::Node> nodes) override;
    [[nodiscard]] HaylenInstance show(const nodes::Node& node) override;
    void writeTransforms(nodes::NodeTree& tree, std::span<const std::uint64_t> keys, std::span<const float> values) override;
    void readWorldTransforms(nodes::NodeTree& tree, std::span<const std::uint64_t> keys, std::span<float> values) override;
    void resetInterpolation(const nodes::Node& node) override;

  private:
    // Finds the nodes of the keys for one call. Throws `core::ContractError` for the first key without a node.
    [[nodiscard]] std::span<const Node3D> find(const nodes::NodeTree& tree, std::span<const std::uint64_t> keys);

    core::TypeDescriptor::Id type;
    std::vector<Node3D> handles;
    std::vector<HaylenInstance> objects;
    Node3D shown;
    std::vector<Node3D> moved;
};

} // namespace haylen::nodes3d
