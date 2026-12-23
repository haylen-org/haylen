// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d337f92ff1606b0025e39a8b09d2feb6998ff1b4fc3339007ed14af281df78e2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/WebTransportsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.WebTransports`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformWebTransports final : public haylen::platform::WebTransportsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::WebTransportConnectionClient(const haylen::platform::WebTransportsClient::Request& request, HaylenCallback events)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::WebTransportConnectionClient open(const haylen::platform::WebTransportsClient::Request& request, HaylenCallback events) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(request, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }
};

} // namespace haylen::test
