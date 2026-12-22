// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `5c8b72097b1e9b9ae7c8b1e197b0e4b5705f0cb47d969c5c10625613020d6cbe`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/NavigationScreenClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.NavigationScreen`, whose object fills the table of the contract with the functions of the class.
class NavigationScreenProvider {
  public:
    virtual ~NavigationScreenProvider() = default;

    NavigationScreenProvider(const NavigationScreenProvider&) = delete;
    NavigationScreenProvider& operator=(const NavigationScreenProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NavigationScreenClient getClient() noexcept {
        return NavigationScreenClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NavigationScreenProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NavigationScreenProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual const haylen::core::Variant& build() = 0;
    virtual void appear() noexcept = 0;
    virtual void appeared() noexcept = 0;
    virtual void disappear() noexcept = 0;
    virtual void disappeared() noexcept = 0;
    virtual void update(float deltaSeconds) noexcept = 0;
    [[nodiscard]] virtual bool back() noexcept = 0;
    virtual void remove() noexcept = 0;

  protected:
    NavigationScreenProvider() = default;

  private:
    static HaylenResult buildEntry(void* self, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationScreenClient::kName, "build", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<NavigationScreenProvider*>(self)->build()); });
    }

    static void appearEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavigationScreenClient::kName, "appear", {}}, [&]() noexcept { static_cast<NavigationScreenProvider*>(self)->appear(); });
    }

    static void appearedEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavigationScreenClient::kName, "appeared", {}}, [&]() noexcept { static_cast<NavigationScreenProvider*>(self)->appeared(); });
    }

    static void disappearEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavigationScreenClient::kName, "disappear", {}}, [&]() noexcept { static_cast<NavigationScreenProvider*>(self)->disappear(); });
    }

    static void disappearedEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavigationScreenClient::kName, "disappeared", {}}, [&]() noexcept { static_cast<NavigationScreenProvider*>(self)->disappeared(); });
    }

    static void updateEntry(void* self, float deltaSeconds) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavigationScreenClient::kName, "update", {}}, [&]() noexcept { static_cast<NavigationScreenProvider*>(self)->update(deltaSeconds); });
    }

    static bool backEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavigationScreenClient::kName, "back", {}}, [&]() noexcept { return static_cast<NavigationScreenProvider*>(self)->back(); });
    }

    static void removeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NavigationScreenClient::kName, "remove", {}}, [&]() noexcept { static_cast<NavigationScreenProvider*>(self)->remove(); });
    }

    [[nodiscard]] static const HaylenUiNavigationScreenTable& getTable() noexcept {
        static constexpr HaylenUiNavigationScreenTable table{.build = &NavigationScreenProvider::buildEntry, .appear = &NavigationScreenProvider::appearEntry, .appeared = &NavigationScreenProvider::appearedEntry, .disappear = &NavigationScreenProvider::disappearEntry, .disappeared = &NavigationScreenProvider::disappearedEntry, .update = &NavigationScreenProvider::updateEntry, .back = &NavigationScreenProvider::backEntry, .remove = &NavigationScreenProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
