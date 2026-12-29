// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `ccb39eddf14045697176bea50e4908babbbcb8cb0a5d340a65039bfc5f10a24b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessModeSourceClient.hpp"
#include "haylen/tweens/TweenClient.hpp"
#include "haylen/tweens/TweenTrackClient.hpp"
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TweensClient getInner() const noexcept {
        return TweensClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const TweensClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle animateTrack(TweenTrackClient track, HaylenCallback finished, const TweensClient::Options& options) = 0;
    virtual void cancel(HaylenHandle tween) = 0;
    virtual void complete(HaylenHandle tween) = 0;
    virtual void pause(HaylenHandle tween) = 0;
    virtual void resume(HaylenHandle tween) = 0;
    virtual void restart(HaylenHandle tween) = 0;
    virtual void reverse(HaylenHandle tween) = 0;
    virtual void seek(HaylenHandle tween, double seconds) = 0;
    virtual void setProgress(HaylenHandle tween, float progress) = 0;
    virtual void setTweenTimeScale(HaylenHandle tween, float scale) = 0;
    [[nodiscard]] virtual TweensClient::State getState(HaylenHandle tween) = 0;
    virtual void cancelTag(std::string_view tag) = 0;
    [[nodiscard]] virtual HaylenHandle play(TweenClient tween) = 0;
    virtual void overwrite(HaylenHandle tween) = 0;
    virtual void completeTag(std::string_view tag, const TweensClient::Completion& options) = 0;
    virtual void pauseTag(std::string_view tag) = 0;
    virtual void resumeTag(std::string_view tag) = 0;
    virtual void cancelAll() = 0;
    virtual void setTagTimeScale(std::string_view tag, float scale) = 0;
    [[nodiscard]] virtual float getTagTimeScale(std::string_view tag) noexcept = 0;
    [[nodiscard]] virtual std::uint32_t getCount() noexcept = 0;

  protected:
    TweensProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult animateEntry(void* self, HaylenInstance object, HaylenString property, HaylenCallback finished, const HaylenTweensTweensOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "animate", {{options == nullptr ? nullptr : &options->header, HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE, "haylen.tweens.Tweens.Options"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release(finished);
            if (options != nullptr && options->header.type == HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE) {
                haylen::core::ContractArguments::release<haylen::core::ProcessModeSourceClient>(options->parent);
                static_cast<TweensProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TweensProvider*>(self)->getKnownChains(), TweensClient::kName, "animate");
            haylen::core::ContractArguments::requireWholeOrNone<haylen::core::ProcessModeSourceClient>(options->parent, TweensClient::kName, "animate", "options.parent");
            const auto optionsValue = TweensClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<TweensProvider*>(self)->animate(object, haylen::core::ContractValues::fromC(property), finished, optionsValue);
        });
        // clang-format on
    }

    static HaylenResult animateTrackEntry(void* self, HaylenObject track, HaylenCallback finished, const HaylenTweensTweensOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "animateTrack", {{options == nullptr ? nullptr : &options->header, HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE, "haylen.tweens.Tweens.Options"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<TweenTrackClient>(track);
            haylen::core::ContractArguments::release(finished);
            if (options != nullptr && options->header.type == HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE) {
                haylen::core::ContractArguments::release<haylen::core::ProcessModeSourceClient>(options->parent);
                static_cast<TweensProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TweensProvider*>(self)->getKnownChains(), TweensClient::kName, "animateTrack");
            haylen::core::ContractArguments::requireWhole<TweenTrackClient>(track, TweensClient::kName, "animateTrack", "track");
            haylen::core::ContractArguments::requireWholeOrNone<haylen::core::ProcessModeSourceClient>(options->parent, TweensClient::kName, "animateTrack", "options.parent");
            const auto optionsValue = TweensClient::Options::fromC(*options);
            handed.pass();
            *result = static_cast<TweensProvider*>(self)->animateTrack(TweenTrackClient(track), finished, optionsValue);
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

    static HaylenResult restartEntry(void* self, HaylenHandle tween, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "restart", {}}, [&] { static_cast<TweensProvider*>(self)->restart(tween); });
    }

    static HaylenResult reverseEntry(void* self, HaylenHandle tween, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "reverse", {}}, [&] { static_cast<TweensProvider*>(self)->reverse(tween); });
    }

    static HaylenResult seekEntry(void* self, HaylenHandle tween, double seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "seek", {}}, [&] { static_cast<TweensProvider*>(self)->seek(tween, seconds); });
    }

    static HaylenResult setProgressEntry(void* self, HaylenHandle tween, float progress, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "setProgress", {}}, [&] { static_cast<TweensProvider*>(self)->setProgress(tween, progress); });
    }

    static HaylenResult setTweenTimeScaleEntry(void* self, HaylenHandle tween, float scale, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "setTweenTimeScale", {}}, [&] { static_cast<TweensProvider*>(self)->setTweenTimeScale(tween, scale); });
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle tween, HaylenTweensTweensState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "getState", {}}, [&] { *result = TweensClient::State::toC(static_cast<TweensProvider*>(self)->getState(tween)); });
    }

    static HaylenResult cancelTagEntry(void* self, HaylenString tag, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "cancelTag", {}}, [&] { static_cast<TweensProvider*>(self)->cancelTag(haylen::core::ContractValues::fromC(tag)); });
    }

    static HaylenResult playEntry(void* self, HaylenObject tween, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "play", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release<TweenClient>(tween);
        }, [&](auto& handed) {
            haylen::core::ContractArguments::requireWhole<TweenClient>(tween, TweensClient::kName, "play", "tween");
            handed.pass();
            *result = static_cast<TweensProvider*>(self)->play(TweenClient(tween));
        });
        // clang-format on
    }

    static HaylenResult overwriteEntry(void* self, HaylenHandle tween, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "overwrite", {}}, [&] { static_cast<TweensProvider*>(self)->overwrite(tween); });
    }

    static HaylenResult completeTagEntry(void* self, HaylenString tag, const HaylenTweensTweensCompletion* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "completeTag", {{options == nullptr ? nullptr : &options->header, HAYLEN_TWEENS_TWEENS_COMPLETION_TYPE, "haylen.tweens.Tweens.Completion"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TweensProvider*>(self)->getKnownChains(), TweensClient::kName, "completeTag");
            static_cast<TweensProvider*>(self)->completeTag(haylen::core::ContractValues::fromC(tag), TweensClient::Completion::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult pauseTagEntry(void* self, HaylenString tag, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "pauseTag", {}}, [&] { static_cast<TweensProvider*>(self)->pauseTag(haylen::core::ContractValues::fromC(tag)); });
    }

    static HaylenResult resumeTagEntry(void* self, HaylenString tag, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "resumeTag", {}}, [&] { static_cast<TweensProvider*>(self)->resumeTag(haylen::core::ContractValues::fromC(tag)); });
    }

    static HaylenResult cancelAllEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "cancelAll", {}}, [&] { static_cast<TweensProvider*>(self)->cancelAll(); });
    }

    static HaylenResult setTagTimeScaleEntry(void* self, HaylenString tag, float scale, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "setTagTimeScale", {}}, [&] { static_cast<TweensProvider*>(self)->setTagTimeScale(haylen::core::ContractValues::fromC(tag), scale); });
    }

    static float getTagTimeScaleEntry(void* self, HaylenString tag) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "getTagTimeScale", {}}, [&]() noexcept { return static_cast<TweensProvider*>(self)->getTagTimeScale(haylen::core::ContractValues::fromC(tag)); });
    }

    static uint32_t getCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweensClient::kName, "getCount", {}}, [&]() noexcept { return static_cast<TweensProvider*>(self)->getCount(); });
    }

    [[nodiscard]] static const HaylenTweensTweensTable& getTable() noexcept {
        static constexpr HaylenTweensTweensTable table{.animate = &TweensProvider::animateEntry, .animateTrack = &TweensProvider::animateTrackEntry, .cancel = &TweensProvider::cancelEntry, .complete = &TweensProvider::completeEntry, .pause = &TweensProvider::pauseEntry, .resume = &TweensProvider::resumeEntry, .restart = &TweensProvider::restartEntry, .reverse = &TweensProvider::reverseEntry, .seek = &TweensProvider::seekEntry, .setProgress = &TweensProvider::setProgressEntry, .setTweenTimeScale = &TweensProvider::setTweenTimeScaleEntry, .getState = &TweensProvider::getStateEntry, .cancelTag = &TweensProvider::cancelTagEntry, .play = &TweensProvider::playEntry, .overwrite = &TweensProvider::overwriteEntry, .completeTag = &TweensProvider::completeTagEntry, .pauseTag = &TweensProvider::pauseTagEntry, .resumeTag = &TweensProvider::resumeTagEntry, .cancelAll = &TweensProvider::cancelAllEntry, .setTagTimeScale = &TweensProvider::setTagTimeScaleEntry, .getTagTimeScale = &TweensProvider::getTagTimeScaleEntry, .getCount = &TweensProvider::getCountEntry};
        return table;
    }
};

} // namespace haylen::tweens
