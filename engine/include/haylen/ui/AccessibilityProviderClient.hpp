// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `9d08081dde36ab271c36a184b33328481e612971b36acb80af4558f615d30a74`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.AccessibilityProvider`, which calls the table of its provider. What screen readers read for something that a plugin draws without nodes of the UI, such as a layer of its own or a game in a play area, and how it answers their actions.
class AccessibilityProviderClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.AccessibilityProvider";

    AccessibilityProviderClient() = default;
    explicit AccessibilityProviderClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiAccessibilityProviderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void describe(AccessibilityElementsClient elements) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, elements.getObject(), failure.getError());
        failure.check(code, kName, "describe");
    }

    [[nodiscard]] bool perform(std::uint64_t element, haylen::platform::AccessibilityClient::Action action) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->perform(self, element, static_cast<std::uint32_t>(action), &result, failure.getError());
        failure.check(code, kName, "perform");
        return result;
    }

  private:
    const HaylenUiAccessibilityProviderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
