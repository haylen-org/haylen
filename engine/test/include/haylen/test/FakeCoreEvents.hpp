// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `71a20389bf1061c7e57f34748aa2fb43d5f6b2576f54828ffdd59d593d9e6e03`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EventsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Events`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreEvents final : public haylen::core::EventsProvider {
  public:
    struct Answers {
        std::function<void(std::uint32_t type, HaylenCallback listener, const haylen::core::EventsClient::ListenOptions& options)> listen;
        std::function<bool(HaylenInstance event, std::string_view channel)> emit;
        std::function<void()> consume;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void listen(std::uint32_t type, HaylenCallback listener, const haylen::core::EventsClient::ListenOptions& options) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(type, listener, options);
            return;
        }
        haylen::core::ContractCallback(listener).release();
    }

    [[nodiscard]] bool emit(HaylenInstance event, std::string_view channel) override {
        calls.emplace_back("emit");
        if (answers.emit) {
            return answers.emit(event, channel);
        }
        return {};
    }

    void consume() override {
        calls.emplace_back("consume");
        if (answers.consume) {
            answers.consume();
        }
    }
};

} // namespace haylen::test
