// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `e0de28c7f13588e4d7963e3f8cfaf3d938b569726bf19fe49f9dd55b320a49e4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/ThemesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.Themes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiThemes final : public haylen::ui::ThemesProvider {
  public:
    struct Answers {
        std::function<void(std::string_view name, const haylen::ui::ThemesClient::Change& options)> setActive;
        std::function<std::string_view()> getActive;
        std::function<bool()> isMoving;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setActive(std::string_view name, const haylen::ui::ThemesClient::Change& options) override {
        calls.emplace_back("setActive");
        if (answers.setActive) {
            answers.setActive(name, options);
        }
    }

    [[nodiscard]] std::string_view getActive() noexcept override {
        calls.emplace_back("getActive");
        if (answers.getActive) {
            return answers.getActive();
        }
        return {};
    }

    [[nodiscard]] bool isMoving() noexcept override {
        calls.emplace_back("isMoving");
        if (answers.isMoving) {
            return answers.isMoving();
        }
        return {};
    }
};

} // namespace haylen::test
