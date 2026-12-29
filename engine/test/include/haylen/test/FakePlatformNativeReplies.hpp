// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e624992ffbe1e28c73bdf7ae98bb6aaf32c65d11fb21095f9da821202808f8c8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/NativeRepliesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.NativeReplies`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNativeReplies final : public haylen::platform::NativeRepliesProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::NativeRepliesClient::Reply& reply)> resolve;
        std::function<void(const haylen::platform::NativeRepliesClient::Event& event)> emit;
        std::function<void(const haylen::platform::NativeRepliesClient::Reply& reply)> finishScreen;
        std::function<void(const haylen::platform::NativeRepliesClient::Restored& restored)> restoreScreen;
        std::function<HaylenHandle(std::string_view event, HaylenOwner owner)> listen;
        std::function<void(HaylenHandle listener)> removeListener;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void resolve(const haylen::platform::NativeRepliesClient::Reply& reply) override {
        calls.emplace_back("resolve");
        if (answers.resolve) {
            answers.resolve(reply);
        }
    }

    void emit(const haylen::platform::NativeRepliesClient::Event& event) override {
        calls.emplace_back("emit");
        if (answers.emit) {
            answers.emit(event);
        }
    }

    void finishScreen(const haylen::platform::NativeRepliesClient::Reply& reply) override {
        calls.emplace_back("finishScreen");
        if (answers.finishScreen) {
            answers.finishScreen(reply);
        }
    }

    void restoreScreen(const haylen::platform::NativeRepliesClient::Restored& restored) override {
        calls.emplace_back("restoreScreen");
        if (answers.restoreScreen) {
            answers.restoreScreen(restored);
        }
    }

    HaylenHandle listen(std::string_view event, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            return answers.listen(event, owner);
        }
        return {};
    }

    void removeListener(HaylenHandle listener) override {
        calls.emplace_back("removeListener");
        if (answers.removeListener) {
            answers.removeListener(listener);
        }
    }
};

} // namespace haylen::test
