// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `ac8f5d0405832c5bd406bd6e94a67ef06caa9384a54af94198e2bc46f9f40e65`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/tweens/TweenTrackProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.tweens.TweenTrack`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensTweenTrack final : public haylen::tweens::TweenTrackProvider {
  public:
    struct Answers {
        std::function<void()> begin;
        std::function<void(float progress, std::int32_t loops)> render;
        std::function<bool()> isAlive;
        std::function<float()> getDistance;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void begin() override {
        calls.emplace_back("begin");
        if (answers.begin) {
            answers.begin();
        }
    }

    void render(float progress, std::int32_t loops) override {
        calls.emplace_back("render");
        if (answers.render) {
            answers.render(progress, loops);
        }
    }

    [[nodiscard]] bool isAlive() noexcept override {
        calls.emplace_back("isAlive");
        if (answers.isAlive) {
            return answers.isAlive();
        }
        return haylen::tweens::TweenTrackProvider::isAlive();
    }

    [[nodiscard]] float getDistance() noexcept override {
        calls.emplace_back("getDistance");
        if (answers.getDistance) {
            return answers.getDistance();
        }
        return haylen::tweens::TweenTrackProvider::getDistance();
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
