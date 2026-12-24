// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `f2deb2c1fffeb11edbf5113078027ed5147325cacbc9a070ef7d681d9964f342`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/LoadingViewProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.scenes.LoadingView`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesLoadingView final : public haylen::scenes::LoadingViewProvider {
  public:
    struct Answers {
        std::function<void()> enter;
        std::function<void()> exit;
        std::function<void(float delta, const haylen::scenes::LoadingViewClient::Progress& progress)> update;
        std::function<void(const haylen::scenes::LoadingViewClient::Progress& progress)> render;
        std::function<void(const haylen::scenes::LoadingViewClient::Progress& progress)> ui;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void enter() override {
        calls.emplace_back("enter");
        if (answers.enter) {
            answers.enter();
            return;
        }
        haylen::scenes::LoadingViewProvider::enter();
    }

    void exit() override {
        calls.emplace_back("exit");
        if (answers.exit) {
            answers.exit();
            return;
        }
        haylen::scenes::LoadingViewProvider::exit();
    }

    void update(float delta, const haylen::scenes::LoadingViewClient::Progress& progress) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(delta, progress);
            return;
        }
        haylen::scenes::LoadingViewProvider::update(delta, progress);
    }

    void render(const haylen::scenes::LoadingViewClient::Progress& progress) override {
        calls.emplace_back("render");
        if (answers.render) {
            answers.render(progress);
        }
    }

    void ui(const haylen::scenes::LoadingViewClient::Progress& progress) override {
        calls.emplace_back("ui");
        if (answers.ui) {
            answers.ui(progress);
            return;
        }
        haylen::scenes::LoadingViewProvider::ui(progress);
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
