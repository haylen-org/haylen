// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `2db793e2eb61740b25d2820702c4b1113dc05c0199fcc8533bf4e351f24f302e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/NativeCallsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.NativeCalls`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNativeCalls final : public haylen::platform::NativeCallsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::NativeCallsClient::Plugins()> getPlugins;
        std::function<void(const haylen::platform::NativeCallsClient::Call& call)> dispatch;
        std::function<void(std::uint64_t id)> cancel;
        std::function<void(std::string_view report)> reportError;
        std::function<void(std::string_view event, std::string_view payload)> deliver;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::NativeCallsClient::Plugins getPlugins() override {
        calls.emplace_back("getPlugins");
        if (answers.getPlugins) {
            return answers.getPlugins();
        }
        return {};
    }

    void dispatch(const haylen::platform::NativeCallsClient::Call& call) override {
        calls.emplace_back("dispatch");
        if (answers.dispatch) {
            answers.dispatch(call);
        }
    }

    void cancel(std::uint64_t id) override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(id);
        }
    }

    void reportError(std::string_view report) override {
        calls.emplace_back("reportError");
        if (answers.reportError) {
            answers.reportError(report);
        }
    }

    void deliver(std::string_view event, std::string_view payload) override {
        calls.emplace_back("deliver");
        if (answers.deliver) {
            answers.deliver(event, payload);
        }
    }
};

} // namespace haylen::test
