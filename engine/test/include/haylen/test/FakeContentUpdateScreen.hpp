// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `802bde43e77052c20cd2a3c3e52adac9f4b45cd19203f7558e5e76c14c4eb0be`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/UpdateScreenProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.content.UpdateScreen`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentUpdateScreen final : public haylen::content::UpdateScreenProvider {
  public:
    struct Answers {
        std::function<void()> show;
        std::function<void(const haylen::content::UpdateScreenClient::Progress& progress)> update;
        std::function<void()> render;
        std::function<void()> hide;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void show() override {
        calls.emplace_back("show");
        if (answers.show) {
            answers.show();
        }
    }

    void update(const haylen::content::UpdateScreenClient::Progress& progress) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(progress);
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
