// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9ff82958049259e604cd7b2be69ea64228c8e9a1b32705077bcc41a0e3896aac`.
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
        std::function<void(const haylen::platform::DisplaysClient::Description& description)> add;
        std::function<void(const haylen::platform::DisplaysClient::Description& description)> update;
        std::function<void(std::string_view id, haylen::platform::DisplaysClient::Presence presence)> setPresence;
        std::function<void(std::string_view id, const haylen::platform::DisplaysClient::Input& input)> postInput;
        std::function<void(std::string_view id)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void add(const haylen::platform::DisplaysClient::Description& description) override {
        calls.emplace_back("add");
        if (answers.add) {
            answers.add(description);
        }
    }

    void update(const haylen::platform::DisplaysClient::Description& description) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(description);
        }
    }

    void setPresence(std::string_view id, haylen::platform::DisplaysClient::Presence presence) override {
        calls.emplace_back("setPresence");
        if (answers.setPresence) {
            answers.setPresence(id, presence);
        }
    }

    void postInput(std::string_view id, const haylen::platform::DisplaysClient::Input& input) override {
        calls.emplace_back("postInput");
        if (answers.postInput) {
            answers.postInput(id, input);
        }
    }

    void remove(std::string_view id) noexcept override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(id);
        }
    }
};

} // namespace haylen::test
