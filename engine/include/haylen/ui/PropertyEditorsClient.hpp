// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `09571c5fed6b61f17ac308ef74f7b4158bd71c30f3b9bc90413e4d9d8f15c0b9`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/PropertyEditorClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.PropertyEditors`, which calls the table of its provider. The editors that tools, such as the `inspector`, show the values of properties with, those of the engine for every kind of value and every value of a style and those that apps and plugins add. The editor of the name of a property answers before the editors of its type, and among the editors that match, the one added last that accepts the value answers.
class PropertyEditorsClient final {
  public:
    // What an editor edits, by either its type or its name.
    struct Match {
        static constexpr std::uint64_t kType = HAYLEN_UI_PROPERTY_EDITORS_MATCH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.PropertyEditors.Match";

        std::string_view type{};
        std::string_view property{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiPropertyEditorsMatch toC(const Match& value) noexcept {
            HaylenUiPropertyEditorsMatch result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = haylen::core::ContractValues::toC(value.type);
            result.property = haylen::core::ContractValues::toC(value.property);
            return result;
        }
        [[nodiscard]] static Match fromC(const HaylenUiPropertyEditorsMatch& value) noexcept {
            Match result;
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.property = haylen::core::ContractValues::fromC(value.property);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.PropertyEditors";

    PropertyEditorsClient() = default;
    explicit PropertyEditorsClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiPropertyEditorsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(const PropertyEditorsClient::Match& match, const haylen::core::Variant& cell, PropertyEditorClient editor, HaylenOwner owner) const {
        const HaylenUiPropertyEditorsMatch matchValue = PropertyEditorsClient::Match::toC(match);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &matchValue, haylen::core::ContractValues::toC(cell), editor.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle editor) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, editor, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenUiPropertyEditorsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
