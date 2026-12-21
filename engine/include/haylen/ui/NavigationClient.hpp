// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `b6dd2d65c8fa8f62d327aceafecc0f0430a34e1a2775c2050dc4a54e203aa040`.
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
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->canGoBack(self, &result, failure.getError());
        failure.check(code, kName, "canGoBack");
        return result;
    }

    [[nodiscard]] bool goBack() const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->goBack(self, &result, failure.getError());
        failure.check(code, kName, "goBack");
        return result;
    }

    void showMessage(const haylen::core::Variant& properties) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->showMessage(self, haylen::core::ContractValues::toC(properties), failure.getError());
        failure.check(code, kName, "showMessage");
    }

  private:
    const HaylenUiNavigationTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
