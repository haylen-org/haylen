#include "ui/ComponentKindsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/style/StyleProperty.hpp"
#include "ui/ContractComponent.hpp"

namespace haylen::ui {

HaylenHandle ComponentKindsService::add(std::string_view kind, const ComponentKindsClient::Description& description, ComponentKindClient component, HaylenOwner owner) {
    if (!component.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The component kind \"{}\" needs the object that makes and paints its nodes.", kind));
    }

    const core::TypeRegistry& types = engine->getTypes();
    const std::uint32_t type = description.type;
    if (type >= types.size()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The component kind \"{}\" names the type {}, which the type registry does not hold. Register the type of its nodes with \"haylen.core.Types\" first.", kind, type));
    }

    std::string name(kind);
    std::vector<std::string> parts;
    for (const HaylenString part : description.parts) {
        parts.emplace_back(core::ContractValues::fromC(part));
    }

    // Each node asks the kind for its object, which must be of the type whose properties the kind declared.
    const ContractComponent::Kind shared{.component = component, .control = description.control, .childLimit = description.childLimit, .focusable = description.focusable};
    try {
        // clang-format off
        ComponentRegistry::Kind registered{
            .type = &types.at(type),
            .create = [shared, type, name]() -> std::unique_ptr<Component> {
                const HaylenInstance made = shared.component.create({.kind = name});
                if (made.pointer == nullptr || made.type != type) {
                    throw std::invalid_argument(std::format("The component kind \"{}\" made the object of a node that is not of the type of its properties.", name));
                }

                return std::make_unique<ContractComponent>(shared, made);
            },
            .parts = std::move(parts),
            .styleProperties = StyleProperty::readAll(core::VariantJson::toJson(description.styleProperties), name),
            .styles = Theme::KindStyles::fromJson(core::VariantJson::toJson(description.styles), name),
            .replaces = description.replaces,
        };
        // clang-format on
        core::Connection connection = ui.getComponents().add(std::move(name), std::move(registered), engine->getKernel().getLifetimes().toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ComponentKindsService::remove(HaylenHandle component) {
    handles.remove(component, std::format("The component kind {} of the UI", component));
}

} // namespace haylen::ui
