// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `462ad7cae1e43cafeac87e1013b0e9d413d9e7c4276eb5d3e1b8724ad966afd7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.PropertyEditor`, which calls the table of its provider. An editor that tools, such as the `inspector`, show a value with in the row of its property. The tool builds the cell that the editor was added with, puts the fields that `show` returns into the nodes that bind them, and hands `read` each field that the person changes.
class PropertyEditorClient final {
  public:
    // The property whose value the editor edits.
    struct Field {
        static constexpr std::uint64_t kType = HAYLEN_UI_PROPERTY_EDITOR_FIELD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.PropertyEditor.Field";

        std::string_view name{};
        std::string_view type{};
        bool readOnly{};
        double minimum{};
        double maximum{};
        double step{};
        std::string_view unit{};
        std::span<const HaylenString> choices{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiPropertyEditorField toC(const Field& value) noexcept {
            HaylenUiPropertyEditorField result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.type = haylen::core::ContractValues::toC(value.type);
            result.readOnly = value.readOnly;
            result.minimum = value.minimum;
            result.maximum = value.maximum;
            result.step = value.step;
            result.unit = haylen::core::ContractValues::toC(value.unit);
            result.choices = value.choices.data();
            result.choicesCount = value.choices.size();
            return result;
        }
        [[nodiscard]] static Field fromC(const HaylenUiPropertyEditorField& value) noexcept {
            Field result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.readOnly = value.readOnly;
            result.minimum = value.minimum;
            result.maximum = value.maximum;
            result.step = value.step;
            result.unit = haylen::core::ContractValues::fromC(value.unit);
            result.choices = value.choicesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.choices, value.choicesCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.PropertyEditor";

    PropertyEditorClient() = default;
    explicit PropertyEditorClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiPropertyEditorTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->accepts == nullptr) {
            return "the function \"accepts\"";
        }
        if (table->show == nullptr) {
            return "the function \"show\"";
        }
        if (table->read == nullptr) {
            return "the function \"read\"";
        }
        return {};
    }

    [[nodiscard]] bool accepts(const PropertyEditorClient::Field& field, const haylen::core::Variant& value) const {
        const HaylenUiPropertyEditorField fieldValue = PropertyEditorClient::Field::toC(field);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->accepts(self, &fieldValue, haylen::core::ContractValues::toC(value), &result, failure.getError());
        failure.check(code, kName, "accepts");
        return result;
    }

    [[nodiscard]] haylen::core::Variant show(const PropertyEditorClient::Field& field, const haylen::core::Variant& value) const {
        const HaylenUiPropertyEditorField fieldValue = PropertyEditorClient::Field::toC(field);
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->show(self, &fieldValue, haylen::core::ContractValues::toC(value), &result, failure.getError());
        failure.check(code, kName, "show");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] haylen::core::Variant read(const PropertyEditorClient::Field& field, const haylen::core::Variant& current, std::string_view changed, const haylen::core::Variant& value) const {
        const HaylenUiPropertyEditorField fieldValue = PropertyEditorClient::Field::toC(field);
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, &fieldValue, haylen::core::ContractValues::toC(current), haylen::core::ContractValues::toC(changed), haylen::core::ContractValues::toC(value), &result, failure.getError());
        failure.check(code, kName, "read");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenUiPropertyEditorTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
