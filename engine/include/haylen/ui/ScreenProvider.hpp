// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `31f235ce17ecb20a7c5d8a750cda560d156d2d1f4181815437e16782a45a8252`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Screen`, whose object fills the table of the contract with the functions of the class.
class ScreenProvider {
  public:
    virtual ~ScreenProvider() = default;

    ScreenProvider(const ScreenProvider&) = delete;
    ScreenProvider& operator=(const ScreenProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ScreenClient getClient() noexcept {
        return ScreenClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ScreenProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ScreenProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual const haylen::core::Variant& build() = 0;
    virtual void appear() noexcept {}
    virtual void appeared() noexcept {}
    virtual void disappear() noexcept {}
    virtual void disappeared() noexcept {}
    virtual void update(float /*deltaSeconds*/) noexcept {}
    [[nodiscard]] virtual bool back() noexcept {
        return false;
    }
    virtual void remove() noexcept {}
    [[nodiscard]] virtual std::string_view getName() noexcept {
        return {};
    }

  protected:
    ScreenProvider() = default;

  private:
    static HaylenResult buildEntry(void* self, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScreenClient::kName, "build", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<ScreenProvider*>(self)->build()); });
    }

    static void appearEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenClient::kName, "appear", {}}, [&]() noexcept { static_cast<ScreenProvider*>(self)->appear(); });
    }

    static void appearedEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenClient::kName, "appeared", {}}, [&]() noexcept { static_cast<ScreenProvider*>(self)->appeared(); });
    }

    static void disappearEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenClient::kName, "disappear", {}}, [&]() noexcept { static_cast<ScreenProvider*>(self)->disappear(); });
    }

    static void disappearedEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenClient::kName, "disappeared", {}}, [&]() noexcept { static_cast<ScreenProvider*>(self)->disappeared(); });
    }

    static void updateEntry(void* self, float deltaSeconds) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenClient::kName, "update", {}}, [&]() noexcept { static_cast<ScreenProvider*>(self)->update(deltaSeconds); });
    }

    static bool backEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenClient::kName, "back", {}}, [&]() noexcept { return static_cast<ScreenProvider*>(self)->back(); });
    }

    static void removeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenClient::kName, "remove", {}}, [&]() noexcept { static_cast<ScreenProvider*>(self)->remove(); });
    }

    static HaylenString getNameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenClient::kName, "getName", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ScreenProvider*>(self)->getName()); });
    }

    [[nodiscard]] static const HaylenUiScreenTable& getTable() noexcept {
        static constexpr HaylenUiScreenTable table{.build = &ScreenProvider::buildEntry, .appear = &ScreenProvider::appearEntry, .appeared = &ScreenProvider::appearedEntry, .disappear = &ScreenProvider::disappearEntry, .disappeared = &ScreenProvider::disappearedEntry, .update = &ScreenProvider::updateEntry, .back = &ScreenProvider::backEntry, .remove = &ScreenProvider::removeEntry, .getName = &ScreenProvider::getNameEntry};
        return table;
    }
};

} // namespace haylen::ui
