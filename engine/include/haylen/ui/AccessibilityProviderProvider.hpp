// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `586c7535334049c5a261925a7fccddbc568b0ecb6f0d4d833e48f8959a8c67e5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"
#include "haylen/ui/AccessibilityProviderClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.AccessibilityProvider`, whose object fills the table of the contract with the functions of the class.
class AccessibilityProviderProvider {
  public:
    virtual ~AccessibilityProviderProvider() = default;

    AccessibilityProviderProvider(const AccessibilityProviderProvider&) = delete;
    AccessibilityProviderProvider& operator=(const AccessibilityProviderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AccessibilityProviderClient getClient() noexcept {
        return AccessibilityProviderClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AccessibilityProviderProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AccessibilityProviderProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void describe(AccessibilityElementsClient elements) = 0;
    [[nodiscard]] virtual bool perform(std::uint64_t element, haylen::platform::AccessibilityClient::Action action) = 0;

  protected:
    AccessibilityProviderProvider() = default;

  private:
    static HaylenResult describeEntry(void* self, HaylenObject elements, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AccessibilityProviderClient::kName, "describe", {}}, [&] { static_cast<AccessibilityProviderProvider*>(self)->describe(AccessibilityElementsClient(elements)); });
    }

    static HaylenResult performEntry(void* self, uint64_t element, uint32_t action, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AccessibilityProviderClient::kName, "perform", {}}, [&] { *result = static_cast<AccessibilityProviderProvider*>(self)->perform(element, static_cast<haylen::platform::AccessibilityClient::Action>(action)); });
    }

    [[nodiscard]] static const HaylenUiAccessibilityProviderTable& getTable() noexcept {
        static constexpr HaylenUiAccessibilityProviderTable table{.describe = &AccessibilityProviderProvider::describeEntry, .perform = &AccessibilityProviderProvider::performEntry};
        return table;
    }
};

} // namespace haylen::ui
