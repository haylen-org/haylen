// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `05df2dd764f68f922d25358fbf86984c6ca53e804a4ea15570be4746df5fc7bf`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/tweens/TweenProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.tweens.Tween`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensTween final : public haylen::tweens::TweenProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getTag;
        std::function<haylen::core::ProcessMode()> getProcessMode;
        std::function<haylen::tweens::TweenClient::TimeSource()> getTimeSource;
        std::function<haylen::core::MotionReduction()> getMotionReduction;
        std::function<bool()> isPlaying;
        std::function<bool()> isActive;
        std::function<bool()> isOwnerEnded;
        std::function<void(float seconds)> advance;
        std::function<void(bool callbacks)> complete;
        std::function<void()> cancel;
        std::function<void()> pause;
        std::function<void()> resume;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getTag() noexcept override {
        calls.emplace_back("getTag");
        if (answers.getTag) {
            return answers.getTag();
        }
        return {};
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode() noexcept override {
        calls.emplace_back("getProcessMode");
        if (answers.getProcessMode) {
            return answers.getProcessMode();
        }
        return {};
    }

    [[nodiscard]] haylen::tweens::TweenClient::TimeSource getTimeSource() noexcept override {
        calls.emplace_back("getTimeSource");
        if (answers.getTimeSource) {
            return answers.getTimeSource();
        }
        return {};
    }

    [[nodiscard]] haylen::core::MotionReduction getMotionReduction() noexcept override {
        calls.emplace_back("getMotionReduction");
        if (answers.getMotionReduction) {
            return answers.getMotionReduction();
        }
        return {};
    }

    [[nodiscard]] bool isPlaying() noexcept override {
        calls.emplace_back("isPlaying");
        if (answers.isPlaying) {
            return answers.isPlaying();
        }
        return {};
    }

    [[nodiscard]] bool isActive() noexcept override {
        calls.emplace_back("isActive");
        if (answers.isActive) {
            return answers.isActive();
        }
        return {};
    }

    [[nodiscard]] bool isOwnerEnded() noexcept override {
        calls.emplace_back("isOwnerEnded");
        if (answers.isOwnerEnded) {
            return answers.isOwnerEnded();
        }
        return {};
    }

    void advance(float seconds) override {
        calls.emplace_back("advance");
        if (answers.advance) {
            answers.advance(seconds);
        }
    }

    void complete(bool callbacks) override {
        calls.emplace_back("complete");
        if (answers.complete) {
            answers.complete(callbacks);
        }
    }

    void cancel() override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel();
        }
    }

    void pause() noexcept override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause();
        }
    }

    void resume() noexcept override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume();
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
