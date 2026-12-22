// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `38cb094699e8b948571ccbd9fc5e745c5a5ba2884a1e8637426eda4da8b18ed6`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/tweens/MotionClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.Motion`, whose object fills the table of the contract with the functions of the class.
class MotionProvider {
  public:
    virtual ~MotionProvider() = default;

    MotionProvider(const MotionProvider&) = delete;
    MotionProvider& operator=(const MotionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MotionClient getClient() noexcept {
        return MotionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MotionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MotionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual const haylen::core::Variant& evaluate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) = 0;
    [[nodiscard]] virtual float getDistance(const haylen::core::Variant& from, const haylen::core::Variant& to) = 0;
    virtual void release() noexcept = 0;

  protected:
    MotionProvider() = default;

  private:
    static HaylenResult evaluateEntry(void* self, HaylenVariant from, HaylenVariant to, float progress, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MotionClient::kName, "evaluate", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<MotionProvider*>(self)->evaluate(haylen::core::ContractValues::fromC(from), haylen::core::ContractValues::fromC(to), progress)); });
    }

    static HaylenResult getDistanceEntry(void* self, HaylenVariant from, HaylenVariant to, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MotionClient::kName, "getDistance", {}}, [&] { *result = static_cast<MotionProvider*>(self)->getDistance(haylen::core::ContractValues::fromC(from), haylen::core::ContractValues::fromC(to)); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MotionClient::kName, "release", {}}, [&]() noexcept { static_cast<MotionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenTweensMotionTable& getTable() noexcept {
        static constexpr HaylenTweensMotionTable table{.evaluate = &MotionProvider::evaluateEntry, .getDistance = &MotionProvider::getDistanceEntry, .release = &MotionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::tweens
