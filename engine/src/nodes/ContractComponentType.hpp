#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/Phase.hpp"
#include "nodes/NodeObjects.hpp"

namespace haylen::nodes {

class NodeTree;

// A component type that a plugin adds through `haylen.nodes.ComponentTypes`, whose components hold the values that the plugin makes and whose pools hand each phase to the plugin once for each tree, with the nodes of the components as objects of the registered type of the nodes of the tree.
class ContractComponentType final : public ComponentType, public std::enable_shared_from_this<ContractComponentType> {
  public:
    // What the plugin declared of the type.
    struct Definition {
        std::string name;
        std::vector<Dimension> dimensions{};
        std::vector<Phase> phases{};
        std::string group{};
        std::vector<std::string> events{};
    };

    // Takes the registry that finishes the pools of its group and the objects that lend the nodes of 2D and of 3D trees, which outlive the type.
    ContractComponentType(const core::TypeDescriptor& valueType, Definition definition, ComponentTypeClient component, const ComponentTypes& registry, NodeObjects& objects2D, NodeObjects& objects3D);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return definition.name;
    }
    [[nodiscard]] std::span<const Dimension> getDimensions() const noexcept override {
        return definition.dimensions;
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return definition.phases;
    }
    [[nodiscard]] std::string_view getGroup() const noexcept override {
        return definition.group;
    }
    [[nodiscard]] std::span<const std::string> getEvents() const noexcept override {
        return definition.events;
    }
    [[nodiscard]] std::unique_ptr<ComponentPool> createPool(NodeTree& tree) const override;

  private:
    // The values of the components of the type in one tree, which the plugin made, and what a phase hands the plugin, kept between phases so a phase that runs again allocates nothing.
    class Pool final : public ComponentPool {
      public:
        Pool(const ContractComponentType& componentType, NodeTree& nodeTree, NodeObjects& lender) noexcept : ComponentPool(componentType), owner(componentType), tree(nodeTree), nodeObjects(lender) {}
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;
        Pool(Pool&&) = delete;
        Pool& operator=(Pool&&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return values.size();
        }
        void add(const Node& node) override;
        void remove(std::size_t index) override;
        void copy(std::size_t index, const Node& node) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return values[index].pointer;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return values[index].pointer;
        }
        void run(Phase phase, const Batch& batch) override;
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

      private:
        // Asks the plugin for the values of a component, and throws for values of another type.
        [[nodiscard]] HaylenInstance make() const;

        const ContractComponentType& owner;
        NodeTree& tree;
        NodeObjects& nodeObjects;
        std::vector<HaylenInstance> values;

        // The components and the nodes that a phase or a question hands the plugin.
        mutable std::vector<HaylenInstance> activeValues;
        std::vector<Node> activeNodes;
    };

    Definition definition;
    ComponentTypeClient component;
    const ComponentTypes& types;
    NodeObjects& objects2D;
    NodeObjects& objects3D;
};

} // namespace haylen::nodes
