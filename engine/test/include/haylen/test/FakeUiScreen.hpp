// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `c4c40eb727c4ae1004cac2eeb9495a2600a858c9d3755f97ddca9c4400b0f445`.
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
        std::function<std::string_view()> getName;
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
            return;
        }
        haylen::ui::ScreenProvider::appear();
    }

    void appeared() noexcept override {
        calls.emplace_back("appeared");
        if (answers.appeared) {
            answers.appeared();
            return;
        }
        haylen::ui::ScreenProvider::appeared();
    }

    void disappear() noexcept override {
        calls.emplace_back("disappear");
        if (answers.disappear) {
            answers.disappear();
            return;
        }
        haylen::ui::ScreenProvider::disappear();
    }

    void disappeared() noexcept override {
        calls.emplace_back("disappeared");
        if (answers.disappeared) {
            answers.disappeared();
            return;
        }
        haylen::ui::ScreenProvider::disappeared();
    }

    void update(float deltaSeconds) noexcept override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(deltaSeconds);
            return;
        }
        haylen::ui::ScreenProvider::update(deltaSeconds);
    }

    [[nodiscard]] bool back() noexcept override {
        calls.emplace_back("back");
        if (answers.back) {
            return answers.back();
        }
        return haylen::ui::ScreenProvider::back();
    }

    void remove() noexcept override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove();
            return;
        }
        haylen::ui::ScreenProvider::remove();
    }

    [[nodiscard]] std::string_view getName() noexcept override {
        calls.emplace_back("getName");
        if (answers.getName) {
            return answers.getName();
        }
        return haylen::ui::ScreenProvider::getName();
    }

  private:
    haylen::core::Variant buildResult;
};

} // namespace haylen::test
