// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `ca3d68e65fccbbbb7578d7bbbc9095ff5c819cac61b1b00636078cb786924afe`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/NavigationClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Navigation`, whose object fills the table of the contract with the functions of the class.
class NavigationProvider {
  public:
    virtual ~NavigationProvider() = default;

    NavigationProvider(const NavigationProvider&) = delete;
    NavigationProvider& operator=(const NavigationProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NavigationClient getClient() noexcept {
        return NavigationClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NavigationProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NavigationProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool canGoBack() = 0;
    [[nodiscard]] virtual bool goBack() = 0;
    virtual void showMessage(const haylen::core::Variant& properties) = 0;

  protected:
    NavigationProvider() = default;

  private:
    static HaylenResult canGoBackEntry(void* self, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "canGoBack", {}}, [&] { *result = static_cast<NavigationProvider*>(self)->canGoBack(); });
    }

    static HaylenResult goBackEntry(void* self, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "goBack", {}}, [&] { *result = static_cast<NavigationProvider*>(self)->goBack(); });
    }

    static HaylenResult showMessageEntry(void* self, HaylenVariant properties, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "showMessage", {}}, [&] { static_cast<NavigationProvider*>(self)->showMessage(haylen::core::ContractValues::fromC(properties)); });
    }

    [[nodiscard]] static const HaylenUiNavigationTable& getTable() noexcept {
        static constexpr HaylenUiNavigationTable table{.canGoBack = &NavigationProvider::canGoBackEntry, .goBack = &NavigationProvider::goBackEntry, .showMessage = &NavigationProvider::showMessageEntry};
        return table;
    }
};

} // namespace haylen::ui
