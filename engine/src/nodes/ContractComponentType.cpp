#include "nodes/ContractComponentType.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/Variant.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::nodes {

ContractComponentType::ContractComponentType(const core::TypeDescriptor& valueType, Definition value, ComponentTypeClient client, const ComponentTypes& registry, NodeObjects& lender2D, NodeObjects& lender3D) : ComponentType(valueType), definition(std::move(value)), component(client), types(registry), objects2D(lender2D), objects3D(lender3D) {}

std::unique_ptr<ComponentPool> ContractComponentType::createPool(NodeTree& tree) const {
    NodeObjects& lender = tree.getDimension() == Dimension::TwoD ? objects2D : objects3D;
    return types.finishPool(definition.group, tree.getDimension(), std::make_unique<Pool>(*this, tree, lender));
}

ContractComponentType::Pool::~Pool() {
    for (const HaylenInstance& made : values) {
        owner.component.destroy(made);
    }
}

HaylenInstance ContractComponentType::Pool::make() const {
    const HaylenInstance made = owner.component.create({.name = owner.definition.name});
    if (made.pointer == nullptr || made.type != owner.getValues().getId()) {
        if (made.pointer != nullptr) {
            owner.component.destroy(made);
        }

        throw std::invalid_argument("The component type \"" + owner.definition.name + "\" made the values of a component that are not of the type of its values.");
    }

    return made;
}

// The place of the values is taken before the plugin makes them, so nothing it made is lost to a failed allocation.
void ContractComponentType::Pool::add(const Node&) {
    values.reserve(values.size() + 1);
    values.push_back(make());
}

// The copy joins the pool only once it took its values, since the setters of the plugin may add and remove components of the type meanwhile.
void ContractComponentType::Pool::copy(std::size_t index, const Node&) {
    const core::TypeDescriptor& described = owner.getValues();
    std::vector<std::pair<const core::TypeDescriptor::Property*, core::Variant>> copied;
    for (const core::TypeDescriptor* part = &described; part != nullptr; part = part->getBase()) {
        for (const core::TypeDescriptor::Property& property : part->getProperties()) {
            if (!property.isReadOnly()) {
                copied.emplace_back(&property, described.read(values[index].pointer, property));
            }
        }
    }

    const HaylenInstance made = make();
    try {
        for (const auto& [property, value] : copied) {
            described.write(made.pointer, *property, value);
        }

        values.push_back(made);
    } catch (...) {
        owner.component.destroy(made);
        throw;
    }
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
