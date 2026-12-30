#include "ui/ComponentKindsService.hpp"

#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/style/StyleProperty.hpp"

namespace haylen::ui {

HaylenHandle ComponentKindsService::add(std::string_view kind, const ComponentKindsClient::Description& description, ComponentKindClient component, HaylenOwner owner) {
    const core::TypeRegistry& types = engine->getTypes();
    const std::uint32_t type = description.type;
    if (type >= types.size()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The component kind \"{}\" names the type {}, which the type registry does not hold. Register the type of its nodes with \"haylen.core.Types\" first.", kind, type));
    }

    std::string name(kind);
    // Each node asks the kind for its object, which must be of the type whose properties the kind declared.
    const ContractComponent::Kind shared{.component = component, .control = description.control, .childLimit = description.childLimit, .focusable = description.focusable, .nodes = nodes};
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
            .parts = toNames(description.parts),
            .events = toNames(description.events),
            .playerProperties = toNames(description.playerProperties),
            .styleProperties = StyleProperty::readAll(core::VariantJson::toJson(description.styleProperties), name),
            .styles = Theme::KindStyles::fromJson(core::VariantJson::toJson(description.styles), name),
            .replaces = description.replaces,
        };
        // clang-format on
        core::Connection connection = ui.getComponents().add(std::move(name), std::move(registered), core::Owners(engine->getKernel()).toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ComponentKindsService::remove(HaylenHandle component) {
    handles.remove(component, std::format("The component kind {} of the UI", component));
}

void ComponentKindsService::emit(HaylenInstance node, std::string_view event, const core::Variant& value) {
    const auto found = nodes->find(node.pointer);
    if (found == nodes->end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The object that tells the event \"{}\" belongs to no node of the UI. Give \"emit\" the object that the \"create\" of the kind made, until \"destroy\" ends it.", event));
    }

    core::ContractError::asInvalidResult([&] { found->second->emit(event, value); });
}

void ComponentKindsService::listKinds(HaylenSink kinds) {
    const ComponentRegistry& components = ui.getComponents();
    for (const std::string& name : components.getKinds()) {
        // The sink may remove a kind, which the list then passes over.
        const KindDescriptor* kind = components.findKind(name);
        if (kind == nullptr) {
            continue;
        }

        const HaylenUiComponentKindsKindEntry written = ComponentKindsClient::KindEntry::toC({.name = name, .type = kind->getType().getId(), .builtIn = kind->isBuiltIn(), .next = nullptr});
        kinds.write(kinds.user, &written);
    }
}

std::vector<std::string> ComponentKindsService::toNames(std::span<const HaylenString> texts) {
    std::vector<std::string> names;
    names.reserve(texts.size());
    for (const HaylenString text : texts) {
        names.emplace_back(core::ContractValues::fromC(text));
    }

    return names;
}

} // namespace haylen::ui
