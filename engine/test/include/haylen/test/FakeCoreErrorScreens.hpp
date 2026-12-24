// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `c5421a2d5341cd43044875cb5e26603e6283278d5657c722f25418907a998c74`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ErrorScreensProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.ErrorScreens`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreErrorScreens final : public haylen::core::ErrorScreensProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::core::ErrorScreenClient screen, HaylenOwner owner)> add;
        std::function<void(HaylenHandle screen)> remove;
        std::function<void(haylen::core::ErrorScreensClient::Action action)> perform;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(haylen::core::ErrorScreenClient screen, HaylenOwner owner) override {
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

    void perform(haylen::core::ErrorScreensClient::Action action) override {
        calls.emplace_back("perform");
        if (answers.perform) {
            answers.perform(action);
        }
    }
};

} // namespace haylen::test
