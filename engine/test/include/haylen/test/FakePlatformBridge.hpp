// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `7993e6dd3888f4210ea09e5e6394dd14985d6f08767fb84ad37ddcc9c35736ab`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/BridgeProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Bridge`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformBridge final : public haylen::platform::BridgeProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::platform::BridgeClient::Call& call, HaylenCallback answer)> call;
        std::function<HaylenHandle(const haylen::platform::BridgeClient::Screen& screen, HaylenCallback answer)> openScreen;
        std::function<void(HaylenHandle call)> cancel;
        std::function<HaylenHandle(std::string_view event, HaylenCallback listener, HaylenOwner owner)> listen;
        std::function<void(HaylenHandle listener)> removeListener;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle call(const haylen::platform::BridgeClient::Call& call, HaylenCallback answer) override {
        calls.emplace_back("call");
        if (answers.call) {
            return answers.call(call, answer);
        }
        haylen::core::ContractCallback(answer).release();
        return {};
    }

    [[nodiscard]] HaylenHandle openScreen(const haylen::platform::BridgeClient::Screen& screen, HaylenCallback answer) override {
        calls.emplace_back("openScreen");
        if (answers.openScreen) {
            return answers.openScreen(screen, answer);
        }
        haylen::core::ContractCallback(answer).release();
        return {};
    }

    void cancel(HaylenHandle call) override {
        calls.emplace_back("cancel");
        if (answers.cancel) {
            answers.cancel(call);
        }
    }

    [[nodiscard]] HaylenHandle listen(std::string_view event, HaylenCallback listener, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            return answers.listen(event, listener, owner);
        }
        haylen::core::ContractCallback(listener).release();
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
