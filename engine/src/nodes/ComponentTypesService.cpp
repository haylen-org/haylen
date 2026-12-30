#include "nodes/ComponentTypesService.hpp"

#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "nodes/ContractComponentType.hpp"

namespace haylen::nodes {

HaylenHandle ComponentTypesService::add(std::string_view name, const ComponentTypesClient::Description& description, ComponentTypeClient component, HaylenOwner owner) {
    const core::TypeRegistry& types = engine->getTypes();
    if (description.type >= types.size()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The component type \"{}\" names the type {}, which the type registry does not hold. Register the type of its values with \"haylen.core.Types\" first.", name, description.type));
    }

    ContractComponentType::Definition definition{.name = std::string(name), .group = std::string(description.group)};
    for (const std::uint32_t dimension : description.dimensions) {
        if (dimension != 2 && dimension != 3) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The component type \"{}\" names the dimension {}. Name 2, 3 or both.", name, dimension));
        }

        definition.dimensions.push_back(static_cast<Dimension>(dimension));
    }

    for (const std::uint32_t phase : description.phases) {
        if (phase > static_cast<std::uint32_t>(Phase::AfterTransforms)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The component type \"{}\" names the phase {}, which the frame does not have.", name, phase));
        }

        definition.phases.push_back(static_cast<Phase>(phase));
    }

    if (definition.dimensions.empty() || definition.phases.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The component type \"{}\" needs at least one dimension and one phase.", name));
    }

    for (const HaylenString& written : description.events) {
        definition.events.emplace_back(core::ContractValues::fromC(written));
    }

    auto type = std::make_shared<ContractComponentType>(types.at(description.type), std::move(definition), component, plugin.getComponentTypes(), *objects2D, *objects3D);
    try {
        core::Connection connection = plugin.addComponentType(std::move(type), core::Owners(engine->getKernel()).toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ComponentTypesService::remove(HaylenHandle component) {
    handles.remove(component, std::format("The component type {} of the nodes", component));
}

void ComponentTypesService::emit(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, const core::Variant& value) {
    const std::shared_ptr<const ComponentType> found = NodeKeys::requireType(plugin, type);
    if (dynamic_cast<const ContractComponentType*>(found.get()) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The component type \"{}\" tells its events by itself. Tell the events of a type that a plugin added with \"haylen.nodes.ComponentTypes\".", type));
    }

    const Component component = NodeKeys::requireComponent(*engine, tree, node, found);
    core::ContractError::asInvalidResult([&] { plugin.emit(component, event, value); });
}

void ComponentTypesService::getEvents(std::string_view type, HaylenSink events) {
    for (const std::string& event : NodeKeys::requireType(plugin, type)->getEvents()) {
        const HaylenNodesComponentTypesEvent written = ComponentTypesClient::Event::toC({.name = event, .next = nullptr});
        events.write(events.user, &written);
    }
}

void ComponentTypesService::listTypes(HaylenSink types) {
    // The sink may add or remove a type, so the loop walks a copy of the list.
    const std::vector<std::shared_ptr<const ComponentType>> added = plugin.getComponentTypes().getTypes();
    std::vector<std::uint32_t> dimensions;
    for (const std::shared_ptr<const ComponentType>& type : added) {
        const std::string name = type->getKey();
        dimensions.clear();
        std::ranges::transform(type->getDimensions(), std::back_inserter(dimensions), [](Dimension dimension) { return static_cast<std::uint32_t>(dimension); });

        const HaylenNodesComponentTypesTypeEntry written = ComponentTypesClient::TypeEntry::toC({.name = name, .type = type->getValues().getId(), .dimensions = dimensions, .group = type->getGroup(), .next = nullptr});
        types.write(types.user, &written);
    }
}

} // namespace haylen::nodes
