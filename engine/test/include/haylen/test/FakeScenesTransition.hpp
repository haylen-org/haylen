// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `3e4abdab97eee8a85b2d888bbcdbdd34bc0b1c86383add240070ce275c920e56`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/TransitionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.scenes.Transition`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesTransition final : public haylen::scenes::TransitionProvider {
  public:
    struct Answers {
        std::function<haylen::scenes::TransitionClient::Needs()> getNeeds;
        std::function<float(float progress)> ease;
        std::function<void(const haylen::scenes::TransitionClient::Frames& frames)> render;
        std::function<void()> release;
        std::function<haylen::scenes::TransitionClient::Placement(haylen::scenes::TransitionClient::Image image, float progress)> getPlacement;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::scenes::TransitionClient::Needs getNeeds() override {
        calls.emplace_back("getNeeds");
        if (answers.getNeeds) {
            return answers.getNeeds();
        }
        return {};
    }

    [[nodiscard]] float ease(float progress) override {
        calls.emplace_back("ease");
        if (answers.ease) {
            return answers.ease(progress);
        }
        return {};
    }

    void render(const haylen::scenes::TransitionClient::Frames& frames) override {
        calls.emplace_back("render");
        if (answers.render) {
            answers.render(frames);
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }

    [[nodiscard]] haylen::scenes::TransitionClient::Placement getPlacement(haylen::scenes::TransitionClient::Image image, float progress) override {
        calls.emplace_back("getPlacement");
        if (answers.getPlacement) {
            return answers.getPlacement(image, progress);
        }
        return haylen::scenes::TransitionProvider::getPlacement(image, progress);
    }
};

} // namespace haylen::test
