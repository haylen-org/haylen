// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `3be6c354ceeef98581b0708e8dafcd640ab3a9afd2828c2a68e416f02c38c671`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/AccessibilityClient.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.AccessibilityElements`, which calls the table of its provider. Where an accessibility provider adds the elements that screen readers read for what it draws, which the UI hands it for the duration of the call.
class AccessibilityElementsClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.AccessibilityElements";

    AccessibilityElementsClient() = default;
    explicit AccessibilityElementsClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiAccessibilityElementsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void add(const platform::AccessibilityClient::Element& element) const {
        const HaylenPlatformAccessibilityElement elementValue = platform::AccessibilityClient::Element::toC(element);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &elementValue, failure.getError());
        failure.check(code, kName, "add");
    }

  private:
    const HaylenUiAccessibilityElementsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
