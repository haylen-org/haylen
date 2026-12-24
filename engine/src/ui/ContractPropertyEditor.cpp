#include "ui/ContractPropertyEditor.hpp"

#include <format>
#include <stdexcept>

#include "core/VariantJson.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ui {

bool ContractPropertyEditor::accepts(const PropertyEditors::Field& field, const core::Variant& value) const {
    std::vector<HaylenString> choices;
    return editor.accepts(toClient(field, choices), value);
}

void ContractPropertyEditor::show(const PropertyEditors::Field& field, const core::Variant& value, core::Json& fields) const {
    std::vector<HaylenString> choices;
    const core::Json shown = core::VariantJson::toJson(editor.show(toClient(field, choices), value));
    if (!shown.is_object()) {
        throw std::invalid_argument(std::format("The property editor of \"{}\" must show a map of the fields of its cell.", field.name));
    }

    fields.update(shown);
}

core::Variant ContractPropertyEditor::read(const PropertyEditors::Field& field, const core::Variant& current, std::string_view changed, const core::Json& value) const {
    std::vector<HaylenString> choices;
    try {
        return editor.read(toClient(field, choices), current, changed, core::VariantJson::fromJson(value));
    } catch (const core::ContractError& failure) {
        if (failure.getResult() == HAYLEN_RESULT_INVALID) {
            throw std::invalid_argument(failure.what());
        }

        throw;
    }
}

PropertyEditorClient::Field ContractPropertyEditor::toClient(const PropertyEditors::Field& field, std::vector<HaylenString>& choices) {
    choices.reserve(field.choices.size());
    for (const std::string& choice : field.choices) {
        choices.push_back(core::ContractValues::toC(std::string_view(choice)));
    }

    PropertyEditorClient::Field told{.name = field.name, .type = field.type, .readOnly = field.readOnly, .unit = field.unit, .choices = choices};
    if (field.range) {
        told.minimum = field.range->min;
        told.maximum = field.range->max;
        told.step = field.range->step;
    }

    return told;
}

} // namespace haylen::ui
