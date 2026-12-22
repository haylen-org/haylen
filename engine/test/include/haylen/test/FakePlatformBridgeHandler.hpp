// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `7de9d5006eac80bf723a02d68de4ae444ed056c66fd4a23628cafdc5160de702`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/BridgeHandlerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.BridgeHandler`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformBridgeHandler final : public haylen::platform::BridgeHandlerProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::NativeCallsClient::Call& call)> call;
        std::function<void(std::uint64_t id)> cancel;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void call(const haylen::platform::NativeCallsClient::Call& call) override {
        calls.emplace_back("call");
        if (answers.call) {
            answers.call(call);
        }
    }

    void cancel(std::uint64_t id) noexcept override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(id);
        }
    }
};

} // namespace haylen::test
