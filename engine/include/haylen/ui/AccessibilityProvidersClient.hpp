// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `f6203e18d25bc56db2985f962e1697c53c55ff302fc4a1321c0b9822460dea7d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/AccessibilityProviderClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.AccessibilityProviders`, which calls the table of its provider. The providers of what screen readers read for what plugins draw without nodes of the UI.
class AccessibilityProvidersClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.AccessibilityProviders";

    AccessibilityProvidersClient() = default;
    explicit AccessibilityProvidersClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiAccessibilityProvidersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view label, AccessibilityProviderClient provider, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(label), provider.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle provider) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, provider, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenUiAccessibilityProvidersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
