// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `14de98b2767da106fec62852a0fdd7ad3c2a8050a192de7d35bbb1c497bd45e3`.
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
        std::function<std::uint64_t(std::string_view event)> addListener;
        std::function<void(std::uint64_t listener)> removeListener;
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

    [[nodiscard]] std::uint64_t addListener(std::string_view event) override {
        calls.emplace_back("addListener");
        if (answers.addListener) {
            return answers.addListener(event);
        }
        return {};
    }

    void removeListener(std::uint64_t listener) override {
        calls.emplace_back("removeListener");
        if (answers.removeListener) {
            answers.removeListener(listener);
        }
    }
};

} // namespace haylen::test
