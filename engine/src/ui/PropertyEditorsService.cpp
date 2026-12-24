#include "ui/PropertyEditorsService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"
#include "ui/ContractPropertyEditor.hpp"

namespace haylen::ui {

HaylenHandle PropertyEditorsService::add(const PropertyEditorsClient::Match& match, const core::Variant& cell, PropertyEditorClient editor, HaylenOwner owner) {
    if (!editor.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A property editor was added without the object that shows and reads its values.");
    }

    const ContractPropertyEditor shared(editor);
    try {
        // clang-format off
        PropertyEditors::Editor added{
            .cell = core::VariantJson::toJson(cell),
            .show = [shared](const PropertyEditors::Field& field, const core::Variant& value, core::Json& fields) { shared.show(field, value, fields); },
            .read = [shared](const PropertyEditors::Field& field, const core::Variant& current, std::string_view changed, const core::Json& value) { return shared.read(field, current, changed, value); },
            .accepts = [shared](const PropertyEditors::Field& field, const core::Variant& value) { return shared.accepts(field, value); },
        };
        // clang-format on
        const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
        return handles.add(ui.getComponents().getPropertyEditors().add({.type = std::string(match.type), .property = std::string(match.property)}, std::move(added), lifetime));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void PropertyEditorsService::remove(HaylenHandle editor) {
    handles.remove(editor, std::format("The property editor {}", editor));
}

} // namespace haylen::ui
