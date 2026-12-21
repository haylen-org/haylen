#include "ui/ComponentKindsService.hpp"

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
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/ContractComponent.hpp"

namespace haylen::ui {

HaylenHandle ComponentKindsService::add(std::string_view kind, std::uint32_t type, ComponentKindClient component, HaylenOwner owner) {
    if (!component.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The component kind \"{}\" needs the object that makes and paints its nodes.", kind));
    }

    const core::TypeRegistry& types = engine->getTypes();
    if (type >= types.size()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The component kind \"{}\" names the type {}, which the type registry does not hold. Register the type of its nodes with \"haylen.core.Types\" first.", kind, type));
    }

    // Each node asks the kind for its object, which must be of the type whose properties the kind declared.
    std::string name(kind);
    // clang-format off
    ComponentRegistry::Kind description{
        .type = &types.at(type),
        .create = [component, type, name]() -> std::unique_ptr<Component> {
            const HaylenInstance made = component.create({.kind = name});
            if (made.pointer == nullptr || made.type != type) {
                throw std::invalid_argument(std::format("The component kind \"{}\" made the object of a node that is not of the type of its properties.", name));
            }

            return std::make_unique<ContractComponent>(component, made);
        },
    };
    // clang-format on

    try {
        core::Connection connection = ui.getComponents().add(std::move(name), std::move(description), engine->getKernel().getLifetimes().toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ComponentKindsService::remove(HaylenHandle component) {
    handles.remove(component, std::format("The component kind {} of the UI", component));
}

} // namespace haylen::ui
