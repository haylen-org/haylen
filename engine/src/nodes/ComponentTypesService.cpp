#include "nodes/ComponentTypesService.hpp"

#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "nodes/ContractComponentType.hpp"

namespace haylen::nodes {

HaylenHandle ComponentTypesService::add(std::string_view name, const ComponentTypesClient::Description& description, ComponentTypeClient component, HaylenOwner owner) {
    if (!component.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The component type \"{}\" needs the object that makes and runs its components.", name));
    }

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

    auto type = std::make_shared<ContractComponentType>(types.at(description.type), std::move(definition), component, *objects2D, *objects3D);
    try {
        core::Connection connection = plugin.addComponentType(std::move(type), engine->getKernel().getLifetimes().toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ComponentTypesService::remove(HaylenHandle component) {
    handles.remove(component, std::format("The component type {} of the nodes", component));
}

} // namespace haylen::nodes
