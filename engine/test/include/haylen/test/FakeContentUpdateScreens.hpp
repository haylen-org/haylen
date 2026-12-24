// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `f67e6ba374b26f1176e0a7b9f8cb447e3eb5cb6658855631d1565e6a9c646f7b`.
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

    HaylenHandle add(haylen::content::UpdateScreenClient screen, HaylenOwner owner) override {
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
