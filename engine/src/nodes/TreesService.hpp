#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeEvent.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/TreesClient.hpp"
#include "haylen/nodes/TreesProvider.hpp"
#include "nodes/NodeObjects.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::nodes {

class NodesPlugin;

// The provider of `haylen.nodes.Trees`, through which plugins make, find, move and destroy the nodes of the trees of the worlds of the engine, by the keys of the trees and of their nodes.
class TreesService final : public TreesProvider {
  public:
    explicit TreesService(NodesPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose jobs update the trees and whose kernel turns the owners of the contract into lifetimes, and the objects that reach the nodes of each dimension, once the plugin starts.
    void start(core::Engine& owner, NodeObjects& nodes2D, NodeObjects& nodes3D) noexcept {
        engine = &owner;
        objects2D = &nodes2D;
        objects3D = &nodes3D;
    }

    [[nodiscard]] std::uint64_t add(std::uint64_t tree, std::uint64_t parent, std::string_view name) override;
    [[nodiscard]] std::uint64_t load(std::uint64_t tree, std::uint64_t parent, const core::Variant& description) override;
    [[nodiscard]] const core::Variant& save(std::uint64_t tree, std::uint64_t node) override;
    [[nodiscard]] std::uint64_t clone(std::uint64_t tree, std::uint64_t node, std::uint64_t parent) override;
    void setParent(std::uint64_t tree, std::uint64_t node, const TreesClient::ParentOptions& options) override;
    void destroy(std::uint64_t tree, std::uint64_t node) override;
    void clear(std::uint64_t tree) override;
    [[nodiscard]] std::uint64_t find(std::uint64_t tree, std::uint64_t from, std::string_view path) override;
    [[nodiscard]] std::uint64_t getParent(std::uint64_t tree, std::uint64_t node) override;
    void getChildren(std::uint64_t tree, std::uint64_t node, HaylenSink children) override;
    [[nodiscard]] std::uint64_t getSize(std::uint64_t tree) override;
    void addTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) override;
    void removeTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) override;
    void getTags(std::uint64_t tree, std::uint64_t node, HaylenSink tags) override;
    void findTagged(std::uint64_t tree, std::string_view tag, HaylenSink nodes) override;
    [[nodiscard]] HaylenInstance getNode(std::uint64_t tree, std::uint64_t node) override;
    void writeTransforms(std::uint64_t tree, std::span<const std::uint64_t> nodes, varn_dataview* values) override;
    void readTransforms(std::uint64_t tree, std::span<const std::uint64_t> nodes, varn_dataview* values) override;
    void update(std::uint64_t tree) override;
    void resetInterpolation(std::uint64_t tree, std::uint64_t node) override;
    void addComponent(std::uint64_t tree, std::uint64_t node, std::string_view type, const core::Variant& options) override;
    void removeComponent(std::uint64_t tree, std::uint64_t node, std::string_view type) override;
    void getComponents(std::uint64_t tree, std::uint64_t node, HaylenSink components) override;
    [[nodiscard]] const core::Variant& getComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property) override;
    void setComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property, const core::Variant& value) override;
    void setProcessMode(std::uint64_t tree, core::ProcessMode mode) override;
    [[nodiscard]] core::ProcessMode getProcessMode(std::uint64_t tree) override;
    void listen(std::uint64_t tree, std::uint64_t node, NodeEvent event, HaylenCallback heard, HaylenOwner owner) override;

  private:
    // Returns the tree with the key. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` when no world holds it.
    [[nodiscard]] std::shared_ptr<NodeTree> require(std::uint64_t tree) const;

    // Returns the node of the key, or an invalid node for 0, which stands for the root of the tree.
    [[nodiscard]] static Node requireOrRoot(const NodeTree& tree, std::uint64_t key);

    // Returns the component type of the name. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for one that the engine lacks.
    [[nodiscard]] std::shared_ptr<const ComponentType> requireType(std::string_view name) const;

    [[nodiscard]] NodeObjects& objectsOf(const NodeTree& tree) const noexcept {
        return tree.getDimension() == Dimension::TwoD ? *objects2D : *objects3D;
    }

    static void write(const std::vector<Node>& nodes, HaylenSink sink);

    NodesPlugin& plugin;
    core::Engine* engine = nullptr;
    NodeObjects* objects2D = nullptr;
    NodeObjects* objects3D = nullptr;

    // The value that the last call answered, which the caller reads before the next one.
    core::Variant answer;
};

} // namespace haylen::nodes
