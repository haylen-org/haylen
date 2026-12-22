// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `85123e88e7c4f144773c25feabb68c11ecb3e321207539e983fe6cabecc36414`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/tweens/InterpolatorClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.Interpolator`, whose object fills the table of the contract with the functions of the class.
class InterpolatorProvider {
  public:
    virtual ~InterpolatorProvider() = default;

    InterpolatorProvider(const InterpolatorProvider&) = delete;
    InterpolatorProvider& operator=(const InterpolatorProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] InterpolatorClient getClient() noexcept {
        return InterpolatorClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static InterpolatorProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<InterpolatorProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual const haylen::core::Variant& interpolate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) = 0;

  protected:
    InterpolatorProvider() = default;

  private:
    static HaylenResult interpolateEntry(void* self, HaylenVariant from, HaylenVariant to, float progress, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InterpolatorClient::kName, "interpolate", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<InterpolatorProvider*>(self)->interpolate(haylen::core::ContractValues::fromC(from), haylen::core::ContractValues::fromC(to), progress)); });
    }

    [[nodiscard]] static const HaylenTweensInterpolatorTable& getTable() noexcept {
        static constexpr HaylenTweensInterpolatorTable table{.interpolate = &InterpolatorProvider::interpolateEntry};
        return table;
    }
};

} // namespace haylen::tweens
