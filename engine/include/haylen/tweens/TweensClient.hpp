// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `1239501bcbbdefca6cf2eb2eed43988fe5da00c78b81fc71be814c63ed016013`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ProcessModeSourceClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/tweens/LoopMode.hpp"
#include "haylen/tweens/TweenClient.hpp"
#include "haylen/tweens/TweenTrackClient.hpp"

namespace haylen::tweens {

// The client of the service `haylen.tweens.Tweens`, which calls the table of its provider. The tweens of one engine, which advance in the stage `haylen.stage.update`, or in `haylen.stage.fixedUpdate` for tweens that take fixed steps, before the plugins and the scenes. Tweens with a tag share the time scale of their tag.
class TweensClient final {
  public:
    // How tweens move to their end at once.
    struct Completion {
        static constexpr std::uint64_t kType = HAYLEN_TWEENS_TWEENS_COMPLETION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.tweens.Tweens.Completion";

        bool withCallbacks{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTweensTweensCompletion toC(const Completion& value) noexcept {
            HaylenTweensTweensCompletion result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.withCallbacks = value.withCallbacks;
            return result;
        }
        [[nodiscard]] static Completion fromC(const HaylenTweensTweensCompletion& value) noexcept {
            Completion result;
            result.withCallbacks = value.withCallbacks;
            result.next = value.header.next;
            return result;
        }
    };

    // What the callback of a tween receives once the tween ends.
    struct Finished {
        static constexpr std::uint64_t kType = HAYLEN_TWEENS_TWEENS_FINISHED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.tweens.Tweens.Finished";

        HaylenHandle tween{};
        bool completed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTweensTweensFinished toC(const Finished& value) noexcept {
            HaylenTweensTweensFinished result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tween = value.tween;
            result.completed = value.completed;
            return result;
        }
        [[nodiscard]] static Finished fromC(const HaylenTweensTweensFinished& value) noexcept {
            Finished result;
            result.tween = value.tween;
            result.completed = value.completed;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a tween is and how it plays.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_TWEENS_TWEENS_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.tweens.Tweens.State";

        double time{};
        float progress{};
        float duration{};
        float timeScale{};
        bool paused{};
        bool reversed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTweensTweensState toC(const State& value) noexcept {
            HaylenTweensTweensState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.time = value.time;
            result.progress = value.progress;
            result.duration = value.duration;
            result.timeScale = value.timeScale;
            result.paused = value.paused;
            result.reversed = value.reversed;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenTweensTweensState& value) noexcept {
            State result;
            result.time = value.time;
            result.progress = value.progress;
            result.duration = value.duration;
            result.timeScale = value.timeScale;
            result.paused = value.paused;
            result.reversed = value.reversed;
            result.next = value.header.next;
            return result;
        }
    };

    // How a tween plays.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.tweens.Tweens.Options";

        haylen::core::Variant from{};
        haylen::core::Variant to{};
        float duration{};
        double delay{};
        std::string_view ease{};
        std::string_view interpolator{};
        std::string_view motion{};
        haylen::core::Variant motionParameters{};
        std::int32_t repeatCount{};
        float repeatDelay{};
        LoopMode loopMode{};
        haylen::core::ProcessMode processMode{};
        haylen::core::ProcessModeSourceClient parent{};
        bool unscaled{};
        std::string_view tag{};
        HaylenOwner target{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTweensTweensOptions toC(const Options& value) {
            HaylenTweensTweensOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.from = haylen::core::ContractValues::toC(value.from);
            result.to = haylen::core::ContractValues::toC(value.to);
            result.duration = value.duration;
            result.delay = value.delay;
            result.ease = haylen::core::ContractValues::toC(value.ease);
            result.interpolator = haylen::core::ContractValues::toC(value.interpolator);
            result.motion = haylen::core::ContractValues::toC(value.motion);
            result.motionParameters = haylen::core::ContractValues::toC(value.motionParameters);
            result.repeatCount = value.repeatCount;
            result.repeatDelay = value.repeatDelay;
            result.loopMode = static_cast<std::uint32_t>(value.loopMode);
            result.processMode = static_cast<std::uint32_t>(value.processMode);
            result.parent = value.parent.getObject();
            result.unscaled = value.unscaled;
            result.tag = haylen::core::ContractValues::toC(value.tag);
            result.target = value.target;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenTweensTweensOptions& value) {
            Options result;
            result.from = haylen::core::ContractValues::fromC(value.from);
            result.to = haylen::core::ContractValues::fromC(value.to);
            result.duration = value.duration;
            result.delay = value.delay;
            result.ease = haylen::core::ContractValues::fromC(value.ease);
            result.interpolator = haylen::core::ContractValues::fromC(value.interpolator);
            result.motion = haylen::core::ContractValues::fromC(value.motion);
            result.motionParameters = haylen::core::ContractValues::fromC(value.motionParameters);
            result.repeatCount = value.repeatCount;
            result.repeatDelay = value.repeatDelay;
            result.loopMode = static_cast<LoopMode>(value.loopMode);
            result.processMode = static_cast<haylen::core::ProcessMode>(value.processMode);
            result.parent = haylen::core::ProcessModeSourceClient(value.parent);
            result.unscaled = value.unscaled;
            result.tag = haylen::core::ContractValues::fromC(value.tag);
            result.target = value.target;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.tweens.Tweens";

    TweensClient() = default;
    explicit TweensClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensTweensTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const TweensClient::Options& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(finished);
            haylen::core::ContractArguments::release<haylen::core::ProcessModeSourceClient>(options.parent.getObject());
        });
        // clang-format on
        const HaylenTweensTweensOptions optionsValue = TweensClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->animate(self, object, haylen::core::ContractValues::toC(property), finished, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "animate");
        return result;
    }

    [[nodiscard]] HaylenHandle animateTrack(TweenTrackClient track, HaylenCallback finished, const TweensClient::Options& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<TweenTrackClient>(track.getObject());
            haylen::core::ContractArguments::release(finished);
            haylen::core::ContractArguments::release<haylen::core::ProcessModeSourceClient>(options.parent.getObject());
        });
        // clang-format on
        const HaylenTweensTweensOptions optionsValue = TweensClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->animateTrack(self, track.getObject(), finished, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "animateTrack");
        return result;
    }

    void cancel(HaylenHandle tween) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, tween, failure.getError());
        failure.check(code, kName, "cancel");
    }

    void complete(HaylenHandle tween) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->complete(self, tween, failure.getError());
        failure.check(code, kName, "complete");
    }

    void pause(HaylenHandle tween) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, tween, failure.getError());
        failure.check(code, kName, "pause");
    }

    void resume(HaylenHandle tween) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resume(self, tween, failure.getError());
        failure.check(code, kName, "resume");
    }

    void restart(HaylenHandle tween) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restart(self, tween, failure.getError());
        failure.check(code, kName, "restart");
    }

    void reverse(HaylenHandle tween) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->reverse(self, tween, failure.getError());
        failure.check(code, kName, "reverse");
    }

    void seek(HaylenHandle tween, double seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->seek(self, tween, seconds, failure.getError());
        failure.check(code, kName, "seek");
    }

    void setProgress(HaylenHandle tween, float progress) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setProgress(self, tween, progress, failure.getError());
        failure.check(code, kName, "setProgress");
    }

    void setTweenTimeScale(HaylenHandle tween, float scale) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTweenTimeScale(self, tween, scale, failure.getError());
        failure.check(code, kName, "setTweenTimeScale");
    }

    [[nodiscard]] TweensClient::State getState(HaylenHandle tween) const {
        HaylenTweensTweensState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, tween, &result, failure.getError());
        failure.check(code, kName, "getState");
        return TweensClient::State::fromC(result);
    }

    void cancelTag(std::string_view tag) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancelTag(self, haylen::core::ContractValues::toC(tag), failure.getError());
        failure.check(code, kName, "cancelTag");
    }

    [[nodiscard]] HaylenHandle play(TweenClient tween) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, tween.getObject(), &result, failure.getError());
        failure.check(code, kName, "play");
        return result;
    }

    void overwrite(HaylenHandle tween) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->overwrite(self, tween, failure.getError());
        failure.check(code, kName, "overwrite");
    }

    void completeTag(std::string_view tag, const TweensClient::Completion& options) const {
        const HaylenTweensTweensCompletion optionsValue = TweensClient::Completion::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->completeTag(self, haylen::core::ContractValues::toC(tag), &optionsValue, failure.getError());
        failure.check(code, kName, "completeTag");
    }

    void pauseTag(std::string_view tag) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pauseTag(self, haylen::core::ContractValues::toC(tag), failure.getError());
        failure.check(code, kName, "pauseTag");
    }

    void resumeTag(std::string_view tag) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resumeTag(self, haylen::core::ContractValues::toC(tag), failure.getError());
        failure.check(code, kName, "resumeTag");
    }

    void cancelAll() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancelAll(self, failure.getError());
        failure.check(code, kName, "cancelAll");
    }

    void setTimeScale(std::string_view tag, float scale) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTimeScale(self, haylen::core::ContractValues::toC(tag), scale, failure.getError());
        failure.check(code, kName, "setTimeScale");
    }

    [[nodiscard]] float getTimeScale(std::string_view tag) const noexcept {
        return table->getTimeScale(self, haylen::core::ContractValues::toC(tag));
    }

    [[nodiscard]] std::uint32_t getCount() const noexcept {
        return table->getCount(self);
    }

  private:
    const HaylenTweensTweensTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
