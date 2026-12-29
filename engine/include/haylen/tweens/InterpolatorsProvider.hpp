// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `7b41fee429f6f5d69bbe997e121620a0f399262ca133a5795174b3047d84b2f8`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/tweens/InterpolatorClient.hpp"
#include "haylen/tweens/InterpolatorsClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.Interpolators`, whose object fills the table of the contract with the functions of the class.
class InterpolatorsProvider {
  public:
    virtual ~InterpolatorsProvider() = default;

    InterpolatorsProvider(const InterpolatorsProvider&) = delete;
    InterpolatorsProvider& operator=(const InterpolatorsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] InterpolatorsClient getClient() noexcept {
        return InterpolatorsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static InterpolatorsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<InterpolatorsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] InterpolatorsClient getInner() const noexcept {
        return InterpolatorsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, InterpolatorClient interpolator, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle interpolator) = 0;

  protected:
    InterpolatorsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject interpolator, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InterpolatorsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<InterpolatorClient>(interpolator, InterpolatorsClient::kName, "add", "interpolator");
            haylen::core::ContractArguments::requireOwner(owner, InterpolatorsClient::kName, "add", "owner");
            *result = static_cast<InterpolatorsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), InterpolatorClient(interpolator), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle interpolator, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InterpolatorsClient::kName, "remove", {}}, [&] { static_cast<InterpolatorsProvider*>(self)->remove(interpolator); });
    }

    [[nodiscard]] static const HaylenTweensInterpolatorsTable& getTable() noexcept {
        static constexpr HaylenTweensInterpolatorsTable table{.add = &InterpolatorsProvider::addEntry, .remove = &InterpolatorsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::tweens
