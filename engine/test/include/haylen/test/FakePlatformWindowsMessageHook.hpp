// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `89a4bdc28afa38b78b51c6e2c9fb88574e8ca4add84efc3ecfc444cf6321f5be`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/WindowsMessageHookProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.WindowsMessageHook`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWindowsMessageHook final : public haylen::platform::WindowsMessageHookProvider {
  public:
    struct Answers {
        std::function<bool(const haylen::platform::WindowsMessageHookClient::Message& message)> message;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool message(const haylen::platform::WindowsMessageHookClient::Message& message) override {
        calls.emplace_back("message");
        if (answers.message) {
            return answers.message(message);
        }
        return {};
    }
};

} // namespace haylen::test
