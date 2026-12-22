// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `df8c2d56e3742dc0a60e265d2c663d81fa19801e5338bb928bfa39dec9565d9f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/content/UpdateScreensProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.content.UpdateScreens`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeContentUpdateScreens final : public haylen::content::UpdateScreensProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::content::UpdateScreenClient screen, HaylenOwner owner)> add;
        std::function<void(HaylenHandle screen)> remove;
        std::function<void(haylen::content::UpdateScreensClient::Action action)> perform;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::content::UpdateScreenClient screen, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(screen, owner);
        }
        return {};
    }

    void remove(HaylenHandle screen) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(screen);
        }
    }

    void perform(haylen::content::UpdateScreensClient::Action action) override {
        calls.emplace_back("perform");
        if (answers.perform) {
            answers.perform(action);
        }
    }
};

} // namespace haylen::test
