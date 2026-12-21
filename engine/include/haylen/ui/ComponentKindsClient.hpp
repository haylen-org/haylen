// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `57833e10208a0496d51ca1cf5a8149c12d6f4a83ffb46a42a68ef2fd847a076e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/ComponentKindClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.ComponentKinds`, which calls the table of its provider. The kinds of nodes that plugins add to the UI, which the trees of the GUIs name like the built-in kinds, such as `{"kind": "gauge", "level": 0.5}`.
class ComponentKindsClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.ComponentKinds";

    ComponentKindsClient() = default;
    explicit ComponentKindsClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiComponentKindsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view kind, std::uint32_t type, ComponentKindClient component, HaylenOwner owner) const {
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, core::ContractValues::toC(kind), type, component.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle component) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, component, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenUiComponentKindsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
