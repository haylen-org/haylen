// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `1bb91d53a86afb7c3243a014a1b69f853655270e39f849133bf08d9a2637899b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/animation/StateGraphTargetProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.animation.StateGraphTarget`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimationStateGraphTarget final : public haylen::animation::StateGraphTargetProvider {
  public:
    struct Answers {
        std::function<bool(std::string_view clip)> hasClip;
        std::function<bool()> canBlend;
        std::function<float(std::string_view clip)> getDuration;
        std::function<haylen::animation::StateGraphTargetClient::Playback()> getPlayback;
        std::function<void(const haylen::animation::StateGraphTargetClient::Play& options)> play;
        std::function<void(const haylen::animation::StateGraphTargetClient::Blend& blend)> blend;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool hasClip(std::string_view clip) override {
        calls.emplace_back("hasClip");
        if (answers.hasClip) {
            return answers.hasClip(clip);
        }
        return {};
    }

    [[nodiscard]] bool canBlend() override {
        calls.emplace_back("canBlend");
        if (answers.canBlend) {
            return answers.canBlend();
        }
        return haylen::animation::StateGraphTargetProvider::canBlend();
    }

    [[nodiscard]] float getDuration(std::string_view clip) override {
        calls.emplace_back("getDuration");
        if (answers.getDuration) {
            return answers.getDuration(clip);
        }
        return {};
    }

    [[nodiscard]] haylen::animation::StateGraphTargetClient::Playback getPlayback() override {
        calls.emplace_back("getPlayback");
        if (answers.getPlayback) {
            return answers.getPlayback();
        }
        return {};
    }

    void play(const haylen::animation::StateGraphTargetClient::Play& options) override {
        calls.emplace_back("play");
        if (answers.play) {
            answers.play(options);
        }
    }

    void blend(const haylen::animation::StateGraphTargetClient::Blend& blend) override {
        calls.emplace_back("blend");
        if (answers.blend) {
            answers.blend(blend);
            return;
        }
        haylen::animation::StateGraphTargetProvider::blend(blend);
    }
};

} // namespace haylen::test
