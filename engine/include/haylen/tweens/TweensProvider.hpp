// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `d9eaf107ad066770d204186c26338c5c722690c902441e5d2116b62e5a6e614e`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/tweens/TweensClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.Tweens`, whose object fills the table of the contract with the functions of the class.
class TweensProvider {
  public:
    virtual ~TweensProvider() = default;

    TweensProvider(const TweensProvider&) = delete;
    TweensProvider& operator=(const TweensProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TweensClient getClient() noexcept {
        return TweensClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TweensProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TweensProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const TweensClient::Options& options) = 0;
    virtual void cancel(HaylenHandle tween) = 0;
    virtual void complete(HaylenHandle tween) = 0;
    virtual void pause(HaylenHandle tween) = 0;
    virtual void resume(HaylenHandle tween) = 0;
    virtual void cancelTag(std::string_view tag) = 0;
    virtual void setTimeScale(std::string_view tag, float scale) = 0;
    [[nodiscard]] virtual float getTimeScale(std::string_view tag) noexcept = 0;
    [[nodiscard]] virtual std::uint32_t getCount() noexcept = 0;

  protected:
    TweensProvider() = default;

  private:
    static HaylenResult animateEntry(void* self, HaylenInstance object, HaylenString property, HaylenCallback finished, const HaylenTweensTweensOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "animate", {{options == nullptr ? nullptr : &options->header, HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE, "haylen.tweens.Tweens.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TweensProvider*>(self)->getKnownChains(), TweensClient::kName, "animate");
            *result = static_cast<TweensProvider*>(self)->animate(object, haylen::core::ContractValues::fromC(property), finished, TweensClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult cancelEntry(void* self, HaylenHandle tween, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "cancel", {}}, [&] { static_cast<TweensProvider*>(self)->cancel(tween); });
    }

    static HaylenResult completeEntry(void* self, HaylenHandle tween, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "complete", {}}, [&] { static_cast<TweensProvider*>(self)->complete(tween); });
    }

    static HaylenResult pauseEntry(void* self, HaylenHandle tween, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "pause", {}}, [&] { static_cast<TweensProvider*>(self)->pause(tween); });
    }

    static HaylenResult resumeEntry(void* self, HaylenHandle tween, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "resume", {}}, [&] { static_cast<TweensProvider*>(self)->resume(tween); });
    }

    static HaylenResult cancelTagEntry(void* self, HaylenString tag, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "cancelTag", {}}, [&] { static_cast<TweensProvider*>(self)->cancelTag(haylen::core::ContractValues::fromC(tag)); });
    }

    static HaylenResult setTimeScaleEntry(void* self, HaylenString tag, float scale, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "setTimeScale", {}}, [&] { static_cast<TweensProvider*>(self)->setTimeScale(haylen::core::ContractValues::fromC(tag), scale); });
    }

    static float getTimeScaleEntry(void* self, HaylenString tag) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "getTimeScale", {}}, [&]() noexcept { return static_cast<TweensProvider*>(self)->getTimeScale(haylen::core::ContractValues::fromC(tag)); });
    }

    static uint32_t getCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "getCount", {}}, [&]() noexcept { return static_cast<TweensProvider*>(self)->getCount(); });
    }

    [[nodiscard]] static const HaylenTweensTweensTable& getTable() noexcept {
        static constexpr HaylenTweensTweensTable table{.animate = &TweensProvider::animateEntry, .cancel = &TweensProvider::cancelEntry, .complete = &TweensProvider::completeEntry, .pause = &TweensProvider::pauseEntry, .resume = &TweensProvider::resumeEntry, .cancelTag = &TweensProvider::cancelTagEntry, .setTimeScale = &TweensProvider::setTimeScaleEntry, .getTimeScale = &TweensProvider::getTimeScaleEntry, .getCount = &TweensProvider::getCountEntry};
        return table;
    }
};

} // namespace haylen::tweens
