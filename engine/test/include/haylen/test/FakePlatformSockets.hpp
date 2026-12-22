// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a9ac844c284e202d7f504211e1fada5c6ee71630217ee2d90b01f09ac2382fe2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/SocketsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Sockets`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformSockets final : public haylen::platform::SocketsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::SocketConnectionClient(std::string_view host, std::int32_t port, const haylen::platform::SocketsClient::Options& options, HaylenCallback events)> connect;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::SocketConnectionClient connect(std::string_view host, std::int32_t port, const haylen::platform::SocketsClient::Options& options, HaylenCallback events) override {
        calls.emplace_back("connect");
        if (answers.connect) {
            return answers.connect(host, port, options, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }
};

} // namespace haylen::test
