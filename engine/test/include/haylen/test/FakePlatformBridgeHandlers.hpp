// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `af24fcd118b568c9780e7a1b39a1daf0fa98e5c5d4c551e9c71f5e1b4319798c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/BridgeHandlersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.BridgeHandlers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformBridgeHandlers final : public haylen::platform::BridgeHandlersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view method, haylen::platform::BridgeHandlerClient handler, HaylenOwner owner)> add;
        std::function<void(HaylenHandle handler)> remove;
        std::function<haylen::platform::BridgeHandlerClient(std::string_view method)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view method, haylen::platform::BridgeHandlerClient handler, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(method, handler, owner);
        }
        return {};
    }

    void remove(HaylenHandle handler) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(handler);
        }
    }

    [[nodiscard]] haylen::platform::BridgeHandlerClient find(std::string_view method) noexcept override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(method);
        }
        return {};
    }
};

} // namespace haylen::test
