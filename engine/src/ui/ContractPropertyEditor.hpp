#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/PropertyEditorClient.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"

namespace haylen::ui {

// An editor that a plugin of any language gives through `haylen.ui.PropertyEditor`, which the tools ask as they ask an editor of C++.
class ContractPropertyEditor final {
  public:
    explicit ContractPropertyEditor(PropertyEditorClient client) noexcept : editor(client) {}

    [[nodiscard]] bool accepts(const PropertyEditors::Field& field, const core::Variant& value) const;
    void show(const PropertyEditors::Field& field, const core::Variant& value, core::Json& fields) const;

    // Throws `std::invalid_argument` for a change that the editor refuses with `invalid`, which makes no value.
    [[nodiscard]] core::Variant read(const PropertyEditors::Field& field, const core::Variant& current, std::string_view changed, const core::Json& value) const;

  private:
    // The field as the contract tells it, whose choices the list keeps during the call.
    [[nodiscard]] static PropertyEditorClient::Field toClient(const PropertyEditors::Field& field, std::vector<HaylenString>& choices);

    PropertyEditorClient editor;
};

} // namespace haylen::ui
