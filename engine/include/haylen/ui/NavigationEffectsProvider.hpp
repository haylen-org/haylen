// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `3945eeba1e37b5f249a6ba11d81f88831f384da99ce5d99817f3619029480df6`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/NavigationEffectClient.hpp"
#include "haylen/ui/NavigationEffectsClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.NavigationEffects`, whose object fills the table of the contract with the functions of the class.
class NavigationEffectsProvider {
  public:
    virtual ~NavigationEffectsProvider() = default;

    NavigationEffectsProvider(const NavigationEffectsProvider&) = delete;
    NavigationEffectsProvider& operator=(const NavigationEffectsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NavigationEffectsClient getClient() noexcept {
        return NavigationEffectsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NavigationEffectsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NavigationEffectsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, NavigationEffectClient effect, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle effect) = 0;

  protected:
    NavigationEffectsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject effect, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationEffectsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<NavigationEffectClient>(effect, NavigationEffectsClient::kName, "add", "effect");
            haylen::core::ContractArguments::requireOwner(owner, NavigationEffectsClient::kName, "add", "owner");
            *result = static_cast<NavigationEffectsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), NavigationEffectClient(effect), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle effect, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationEffectsClient::kName, "remove", {}}, [&] { static_cast<NavigationEffectsProvider*>(self)->remove(effect); });
    }

    [[nodiscard]] static const HaylenUiNavigationEffectsTable& getTable() noexcept {
        static constexpr HaylenUiNavigationEffectsTable table{.add = &NavigationEffectsProvider::addEntry, .remove = &NavigationEffectsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
