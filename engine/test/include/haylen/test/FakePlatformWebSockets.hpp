// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b0e270a8078ab324bd56fcf52e3fca0b35de6568d5a831313a3da5a750d2f56d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/WebSocketsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.WebSockets`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWebSockets final : public haylen::platform::WebSocketsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::WebSocketConnectionClient(std::string_view url, std::span<const HaylenString> protocols, HaylenCallback events)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::WebSocketConnectionClient open(std::string_view url, std::span<const HaylenString> protocols, HaylenCallback events) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(url, protocols, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }
};

} // namespace haylen::test
