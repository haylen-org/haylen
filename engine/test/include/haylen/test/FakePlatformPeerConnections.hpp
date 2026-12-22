// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `4f255c309fd64041e0f7adf435887910689302928214b79fff69f5bbcfbe51f3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/PeerConnectionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.PeerConnections`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformPeerConnections final : public haylen::platform::PeerConnectionsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::PeerConnectionClient(std::string_view configuration, HaylenCallback events)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::PeerConnectionClient open(std::string_view configuration, HaylenCallback events) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(configuration, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }
};

} // namespace haylen::test
