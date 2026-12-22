// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `d5cb76e1a371ef1efd6a0bc5b02ad523ec2df04f46960483177569a7e90720a3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/ScreenProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.Screen`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiScreen final : public haylen::ui::ScreenProvider {
  public:
    struct Answers {
        std::function<haylen::core::Variant()> build;
        std::function<void()> appear;
        std::function<void()> appeared;
        std::function<void()> disappear;
        std::function<void()> disappeared;
        std::function<void(float deltaSeconds)> update;
        std::function<bool()> back;
        std::function<void()> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] const haylen::core::Variant& build() override {
        calls.emplace_back("build");
        buildResult = answers.build ? answers.build() : haylen::core::Variant();
        return buildResult;
    }

    void appear() noexcept override {
        calls.emplace_back("appear");
        if (answers.appear) {
            answers.appear();
        }
    }

    void appeared() noexcept override {
        calls.emplace_back("appeared");
        if (answers.appeared) {
            answers.appeared();
        }
    }

    void disappear() noexcept override {
        calls.emplace_back("disappear");
        if (answers.disappear) {
            answers.disappear();
        }
    }

    void disappeared() noexcept override {
        calls.emplace_back("disappeared");
        if (answers.disappeared) {
            answers.disappeared();
        }
    }

    void update(float deltaSeconds) noexcept override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(deltaSeconds);
        }
    }

    [[nodiscard]] bool back() noexcept override {
        calls.emplace_back("back");
        if (answers.back) {
            return answers.back();
        }
        return {};
    }

    void remove() noexcept override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove();
        }
    }

  private:
    haylen::core::Variant buildResult;
};

} // namespace haylen::test
