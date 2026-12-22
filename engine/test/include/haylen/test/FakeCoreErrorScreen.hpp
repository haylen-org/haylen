// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `f93d9aaab3bc92d7225e00746e1da9b6b95c12b6ec05825dec9310b482ad0c27`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ErrorScreenProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.core.ErrorScreen`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreErrorScreen final : public haylen::core::ErrorScreenProvider {
  public:
    struct Answers {
        std::function<void(const haylen::core::ErrorScreenClient::Error& stopped)> show;
        std::function<void()> update;
        std::function<void()> render;
        std::function<void()> hide;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void show(const haylen::core::ErrorScreenClient::Error& stopped) override {
        calls.emplace_back("show");
        if (answers.show) {
            answers.show(stopped);
        }
    }

    void update() override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update();
        }
    }

    void render() override {
        calls.emplace_back("render");
        if (answers.render) {
            answers.render();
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
