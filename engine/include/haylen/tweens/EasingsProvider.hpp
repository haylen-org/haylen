// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `920cb2d5c9867146c78253f7d9298b090ff9a51f274f6fd27dcbca3d96c4d141`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/tweens/EasingClient.hpp"
#include "haylen/tweens/EasingsClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.Easings`, whose object fills the table of the contract with the functions of the class.
class EasingsProvider {
  public:
    virtual ~EasingsProvider() = default;

    EasingsProvider(const EasingsProvider&) = delete;
    EasingsProvider& operator=(const EasingsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EasingsClient getClient() noexcept {
        return EasingsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EasingsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EasingsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] EasingsClient getInner() const noexcept {
        return EasingsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, EasingClient easing, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle easing) = 0;

  protected:
    EasingsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject easing, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EasingsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<EasingClient>(easing, EasingsClient::kName, "add", "easing");
            haylen::core::ContractArguments::requireOwner(owner, EasingsClient::kName, "add", "owner");
            *result = static_cast<EasingsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), EasingClient(easing), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle easing, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EasingsClient::kName, "remove", {}}, [&] { static_cast<EasingsProvider*>(self)->remove(easing); });
    }

    [[nodiscard]] static const HaylenTweensEasingsTable& getTable() noexcept {
        static constexpr HaylenTweensEasingsTable table{.add = &EasingsProvider::addEntry, .remove = &EasingsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::tweens
