// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `5a511b28fc90b3c5d1bb79480e060570c3620821d00655ae21c085de41d5c0a4`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/AccessibilityProviderClient.hpp"
#include "haylen/ui/AccessibilityProvidersClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.AccessibilityProviders`, whose object fills the table of the contract with the functions of the class.
class AccessibilityProvidersProvider {
  public:
    virtual ~AccessibilityProvidersProvider() = default;

    AccessibilityProvidersProvider(const AccessibilityProvidersProvider&) = delete;
    AccessibilityProvidersProvider& operator=(const AccessibilityProvidersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AccessibilityProvidersClient getClient() noexcept {
        return AccessibilityProvidersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AccessibilityProvidersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AccessibilityProvidersProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view label, AccessibilityProviderClient provider, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle provider) = 0;

  protected:
    AccessibilityProvidersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString label, HaylenObject provider, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AccessibilityProvidersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<AccessibilityProviderClient>(provider, AccessibilityProvidersClient::kName, "add", "provider");
            haylen::core::ContractArguments::requireOwner(owner, AccessibilityProvidersClient::kName, "add", "owner");
            *result = static_cast<AccessibilityProvidersProvider*>(self)->add(haylen::core::ContractValues::fromC(label), AccessibilityProviderClient(provider), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle provider, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AccessibilityProvidersClient::kName, "remove", {}}, [&] { static_cast<AccessibilityProvidersProvider*>(self)->remove(provider); });
    }

    [[nodiscard]] static const HaylenUiAccessibilityProvidersTable& getTable() noexcept {
        static constexpr HaylenUiAccessibilityProvidersTable table{.add = &AccessibilityProvidersProvider::addEntry, .remove = &AccessibilityProvidersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
