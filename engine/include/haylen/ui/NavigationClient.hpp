// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `c45a1635318f25fbeb151bc6b31142d8bd419e90b7a5c3f923bbe986547c9d59`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.Navigation`, which calls the table of its provider. The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages.
class NavigationClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.Navigation";

    NavigationClient() = default;
    explicit NavigationClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiNavigationTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool canGoBack() const {
        bool result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->canGoBack(self, &result, failure.getError());
        failure.check(code, kName, "canGoBack");
        return result;
    }

    [[nodiscard]] bool goBack() const {
        bool result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->goBack(self, &result, failure.getError());
        failure.check(code, kName, "goBack");
        return result;
    }

    void showMessage(const core::Variant& properties) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->showMessage(self, core::ContractValues::toC(properties), failure.getError());
        failure.check(code, kName, "showMessage");
    }

  private:
    const HaylenUiNavigationTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
