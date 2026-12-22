// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f579e4c14cc72370b471b74761c2971a020e2994c8ff3fe1419be9c333808140`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/TurnScreenProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.TurnScreen`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformTurnScreen final : public haylen::platform::TurnScreenProvider {
  public:
    struct Answers {
        std::function<bool()> isWindowShapeFree;
        std::function<bool()> isWindowFillingScreen;
        std::function<void(const haylen::platform::TurnScreenClient::Request& request)> show;
        std::function<void()> hide;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool isWindowShapeFree() noexcept override {
        calls.emplace_back("isWindowShapeFree");
        if (answers.isWindowShapeFree) {
            return answers.isWindowShapeFree();
        }
        return {};
    }

    [[nodiscard]] bool isWindowFillingScreen() noexcept override {
        calls.emplace_back("isWindowFillingScreen");
        if (answers.isWindowFillingScreen) {
            return answers.isWindowFillingScreen();
        }
        return {};
    }

    void show(const haylen::platform::TurnScreenClient::Request& request) override {
        calls.emplace_back("show");
        if (answers.show) {
            answers.show(request);
        }
    }

    void hide() noexcept override {
        calls.emplace_back("hide");
        if (answers.hide) {
            answers.hide();
        }
    }
};

} // namespace haylen::test
