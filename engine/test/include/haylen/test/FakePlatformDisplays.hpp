// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `784de74c119b07d80a8d714f84b2d8a04a3cd7fc3b6e5c1cc7a12e0342a4ae02`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/DisplaysProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Displays`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformDisplays final : public haylen::platform::DisplaysProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::platform::DisplaysClient::Description& description, HaylenOwner owner)> add;
        std::function<void(HaylenHandle display, const haylen::platform::DisplaysClient::Description& description)> update;
        std::function<void(HaylenHandle display, haylen::platform::DisplaysClient::Presence presence)> setPresence;
        std::function<void(HaylenHandle display, const haylen::platform::DisplaysClient::Input& input)> postInput;
        std::function<void(HaylenHandle display)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(const haylen::platform::DisplaysClient::Description& description, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(description, owner);
        }
        return {};
    }

    void update(HaylenHandle display, const haylen::platform::DisplaysClient::Description& description) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(display, description);
        }
    }

    void setPresence(HaylenHandle display, haylen::platform::DisplaysClient::Presence presence) override {
        calls.emplace_back("setPresence");
        if (answers.setPresence) {
            answers.setPresence(display, presence);
        }
    }

    void postInput(HaylenHandle display, const haylen::platform::DisplaysClient::Input& input) override {
        calls.emplace_back("postInput");
        if (answers.postInput) {
            answers.postInput(display, input);
        }
    }

    void remove(HaylenHandle display) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(display);
        }
    }
};

} // namespace haylen::test
