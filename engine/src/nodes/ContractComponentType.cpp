#include "nodes/ContractComponentType.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/nodes/NodeTree.hpp"

namespace haylen::nodes {

ContractComponentType::ContractComponentType(const core::TypeDescriptor& valueType, Definition value, ComponentTypeClient client, NodeObjects& lender2D, NodeObjects& lender3D) : ComponentType(valueType), definition(std::move(value)), component(client), objects2D(lender2D), objects3D(lender3D) {}

std::unique_ptr<ComponentPool> ContractComponentType::createPool(NodeTree& tree) const {
    NodeObjects& lender = tree.getDimension() == Dimension::TwoD ? objects2D : objects3D;
    return std::make_unique<Pool>(*this, tree, lender);
}

ContractComponentType::Pool::~Pool() {
    for (const HaylenInstance& made : values) {
        owner.component.destroy(made);
    }
}

// The place of the values is taken before the plugin makes them, so nothing it made is lost to a failed allocation.
void ContractComponentType::Pool::add(const Node&) {
    values.reserve(values.size() + 1);
    const HaylenInstance made = owner.component.create({.name = owner.definition.name});
    if (made.pointer == nullptr || made.type != owner.getValues().getId()) {
        if (made.pointer != nullptr) {
            owner.component.destroy(made);
        }

        throw std::invalid_argument("The component type \"" + owner.definition.name + "\" made the values of a component that are not of the type of its values.");
    }

    values.push_back(made);
}

// The plugin destroys the values once the tree finished the removal, which may be the last thing that the type does.
void ContractComponentType::Pool::remove(std::size_t index) {
    tree.getComponents().endLater([type = owner.shared_from_this(), made = values[index]] { type->component.destroy(made); });
    values[index] = values.back();
    values.pop_back();
}

void ContractComponentType::Pool::run(Phase phase, const Batch& batch) {
    activeValues.clear();
    activeNodes.clear();
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (batch.active[index] != 0) {
            activeValues.push_back(values[index]);
            activeNodes.push_back(batch.nodes[index]);
        }
    }

    if (activeValues.empty()) {
        return;
    }

    const std::span<const HaylenInstance> lent = nodeObjects.lend(activeNodes);
    owner.component.run(phase, {.seconds = batch.deltaSeconds, .components = activeValues, .nodes = lent});
}

bool ContractComponentType::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    activeValues.clear();
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (active[index] != 0) {
            activeValues.push_back(values[index]);
        }
    }

    return !activeValues.empty() && owner.component.isAnimating(activeValues);
}

} // namespace haylen::nodes
