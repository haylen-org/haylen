// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `2178518ce15a518dfc6552023250763ae00976a73edfea5c7517a4361f671074`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.AccessibilityElements`, whose object fills the table of the contract with the functions of the class.
class AccessibilityElementsProvider {
  public:
    virtual ~AccessibilityElementsProvider() = default;

    AccessibilityElementsProvider(const AccessibilityElementsProvider&) = delete;
    AccessibilityElementsProvider& operator=(const AccessibilityElementsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AccessibilityElementsClient getClient() noexcept {
        return AccessibilityElementsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void add(const haylen::platform::AccessibilityClient::Element& element) = 0;

  protected:
    AccessibilityElementsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, const HaylenPlatformAccessibilityElement* element, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AccessibilityElementsClient::kName, "add", {{element == nullptr ? nullptr : &element->header, HAYLEN_PLATFORM_ACCESSIBILITY_ELEMENT_TYPE, "haylen.platform.Accessibility.Element"}}}, [&] {
            haylen::core::ContractChain::requireKnown(element->header.next, static_cast<AccessibilityElementsProvider*>(self)->getKnownChains(), AccessibilityElementsClient::kName, "add");
            static_cast<AccessibilityElementsProvider*>(self)->add(haylen::platform::AccessibilityClient::Element::fromC(*element));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenUiAccessibilityElementsTable& getTable() noexcept {
        static constexpr HaylenUiAccessibilityElementsTable table{.add = &AccessibilityElementsProvider::addEntry};
        return table;
    }
};

} // namespace haylen::ui
