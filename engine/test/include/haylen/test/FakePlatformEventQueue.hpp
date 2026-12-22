// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `907f48cc049212c4b5cf60ee44a74fc2b5f6ecfeeb9dd8f22a8c05cf6776cf0a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/EventQueueProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.EventQueue`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformEventQueue final : public haylen::platform::EventQueueProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::EventQueueClient::Event& event)> post;
        std::function<void(const haylen::platform::EventQueueClient::Event& event)> handle;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void post(const haylen::platform::EventQueueClient::Event& event) override {
        calls.emplace_back("post");
        if (answers.post) {
            answers.post(event);
        }
    }

    void handle(const haylen::platform::EventQueueClient::Event& event) override {
        calls.emplace_back("handle");
        if (answers.handle) {
            answers.handle(event);
        }
    }
};

} // namespace haylen::test
