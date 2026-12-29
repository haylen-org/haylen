// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `ec83a500a3a49ef3bbd7e4bd82908c89bf782ad00d28ccdd90825e6e621dfdd9`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/tweens/TweensProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.tweens.Tweens`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensTweens final : public haylen::tweens::TweensProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenInstance object, std::string_view property, HaylenCallback finished, const haylen::tweens::TweensClient::Options& options)> animate;
        std::function<HaylenHandle(haylen::tweens::TweenTrackClient track, HaylenCallback finished, const haylen::tweens::TweensClient::Options& options)> animateTrack;
        std::function<void(HaylenHandle tween)> cancel;
        std::function<void(HaylenHandle tween)> complete;
        std::function<void(HaylenHandle tween)> pause;
        std::function<void(HaylenHandle tween)> resume;
        std::function<void(HaylenHandle tween)> restart;
        std::function<void(HaylenHandle tween)> reverse;
        std::function<void(HaylenHandle tween, double seconds)> seek;
        std::function<void(HaylenHandle tween, float progress)> setProgress;
        std::function<void(HaylenHandle tween, float scale)> setTweenTimeScale;
        std::function<haylen::tweens::TweensClient::State(HaylenHandle tween)> getState;
        std::function<void(std::string_view tag)> cancelTag;
        std::function<HaylenHandle(haylen::tweens::TweenClient tween)> play;
        std::function<void(HaylenHandle tween)> overwrite;
        std::function<void(std::string_view tag, const haylen::tweens::TweensClient::Completion& options)> completeTag;
        std::function<void(std::string_view tag)> pauseTag;
        std::function<void(std::string_view tag)> resumeTag;
        std::function<void()> cancelAll;
        std::function<void(std::string_view tag, float scale)> setTagTimeScale;
        std::function<float(std::string_view tag)> getTagTimeScale;
        std::function<std::uint32_t()> getCount;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const haylen::tweens::TweensClient::Options& options) override {
        calls.emplace_back("animate");
        if (answers.animate) {
            return answers.animate(object, property, finished, options);
        }
        haylen::core::ContractCallback(finished).release();
        return {};
    }

    [[nodiscard]] HaylenHandle animateTrack(haylen::tweens::TweenTrackClient track, HaylenCallback finished, const haylen::tweens::TweensClient::Options& options) override {
        calls.emplace_back("animateTrack");
        if (answers.animateTrack) {
            return answers.animateTrack(track, finished, options);
        }
        haylen::core::ContractCallback(finished).release();
        return {};
    }

    void cancel(HaylenHandle tween) override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(tween);
        }
    }

    void complete(HaylenHandle tween) override {
        calls.emplace_back("complete");
        if (answers.complete) {
            answers.complete(tween);
        }
    }

    void pause(HaylenHandle tween) override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause(tween);
        }
    }

    void resume(HaylenHandle tween) override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume(tween);
        }
    }

    void restart(HaylenHandle tween) override {
        calls.emplace_back("restart");
        if (answers.restart) {
            answers.restart(tween);
        }
    }

    void reverse(HaylenHandle tween) override {
        calls.emplace_back("reverse");
        if (answers.reverse) {
            answers.reverse(tween);
        }
    }

    void seek(HaylenHandle tween, double seconds) override {
        calls.emplace_back("seek");
        if (answers.seek) {
            answers.seek(tween, seconds);
        }
    }

    void setProgress(HaylenHandle tween, float progress) override {
        calls.emplace_back("setProgress");
        if (answers.setProgress) {
            answers.setProgress(tween, progress);
        }
    }

    void setTweenTimeScale(HaylenHandle tween, float scale) override {
        calls.emplace_back("setTweenTimeScale");
        if (answers.setTweenTimeScale) {
            answers.setTweenTimeScale(tween, scale);
        }
    }

    [[nodiscard]] haylen::tweens::TweensClient::State getState(HaylenHandle tween) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(tween);
        }
        return {};
    }

    void cancelTag(std::string_view tag) override {
        calls.emplace_back("cancelTag");
        if (answers.cancelTag) {
            answers.cancelTag(tag);
        }
    }

    [[nodiscard]] HaylenHandle play(haylen::tweens::TweenClient tween) override {
        calls.emplace_back("play");
        if (answers.play) {
            return answers.play(tween);
        }
        return {};
    }

    void overwrite(HaylenHandle tween) override {
        calls.emplace_back("overwrite");
        if (answers.overwrite) {
            answers.overwrite(tween);
        }
    }

    void completeTag(std::string_view tag, const haylen::tweens::TweensClient::Completion& options) override {
        calls.emplace_back("completeTag");
        if (answers.completeTag) {
            answers.completeTag(tag, options);
        }
    }

    void pauseTag(std::string_view tag) override {
        calls.emplace_back("pauseTag");
        if (answers.pauseTag) {
            answers.pauseTag(tag);
        }
    }

    void resumeTag(std::string_view tag) override {
        calls.emplace_back("resumeTag");
        if (answers.resumeTag) {
            answers.resumeTag(tag);
        }
    }

    void cancelAll() override {
        calls.emplace_back("cancelAll");
        if (answers.cancelAll) {
            answers.cancelAll();
        }
    }

    void setTagTimeScale(std::string_view tag, float scale) override {
        calls.emplace_back("setTagTimeScale");
        if (answers.setTagTimeScale) {
            answers.setTagTimeScale(tag, scale);
        }
    }

    [[nodiscard]] float getTagTimeScale(std::string_view tag) noexcept override {
        calls.emplace_back("getTagTimeScale");
        if (answers.getTagTimeScale) {
            return answers.getTagTimeScale(tag);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        calls.emplace_back("getCount");
        if (answers.getCount) {
            return answers.getCount();
        }
        return {};
    }
};

} // namespace haylen::test
