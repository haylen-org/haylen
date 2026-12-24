// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `9df9e809d885f7002c65a731783d386d63359a1b02f73e391ae762b29c865e0e`.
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->add == nullptr) {
            return "the function \"add\"";
        }
        return {};
    }

    void add(const haylen::platform::AccessibilityClient::Element& element) const {
        const HaylenPlatformAccessibilityElement elementValue = haylen::platform::AccessibilityClient::Element::toC(element);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &elementValue, failure.getError());
        failure.check(code, kName, "add");
    }

  private:
    const HaylenUiAccessibilityElementsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
