// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `5910872df29995ae31c760e3889a2776c3163ea8399d8db6ea01ffc03e9867f3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/tweens/TweenTrackClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.TweenTrack`, whose object fills the table of the contract with the functions of the class.
class TweenTrackProvider {
  public:
    virtual ~TweenTrackProvider() = default;

    TweenTrackProvider(const TweenTrackProvider&) = delete;
    TweenTrackProvider& operator=(const TweenTrackProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TweenTrackClient getClient() noexcept {
        return TweenTrackClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TweenTrackProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TweenTrackProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void begin() = 0;
    virtual void render(float progress, std::int32_t loops) = 0;
    [[nodiscard]] virtual bool isAlive() noexcept {
        return true;
    }
    [[nodiscard]] virtual float getDistance() {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The track tells no distance, so its tween takes a duration and no speed.");
    }
    virtual void release() noexcept = 0;

  protected:
    TweenTrackProvider() = default;

  private:
    static HaylenResult beginEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweenTrackClient::kName, "begin", {}}, [&] { static_cast<TweenTrackProvider*>(self)->begin(); });
    }

    static HaylenResult renderEntry(void* self, float progress, int32_t loops, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweenTrackClient::kName, "render", {}}, [&] { static_cast<TweenTrackProvider*>(self)->render(progress, loops); });
    }

    static bool isAliveEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenTrackClient::kName, "isAlive", {}}, [&]() noexcept { return static_cast<TweenTrackProvider*>(self)->isAlive(); });
    }

    static HaylenResult getDistanceEntry(void* self, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweenTrackClient::kName, "getDistance", {}}, [&] { *result = static_cast<TweenTrackProvider*>(self)->getDistance(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenTrackClient::kName, "release", {}}, [&]() noexcept { static_cast<TweenTrackProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenTweensTweenTrackTable& getTable() noexcept {
        static constexpr HaylenTweensTweenTrackTable table{.begin = &TweenTrackProvider::beginEntry, .render = &TweenTrackProvider::renderEntry, .isAlive = &TweenTrackProvider::isAliveEntry, .getDistance = &TweenTrackProvider::getDistanceEntry, .release = &TweenTrackProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::tweens
