// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `34b935814567fad85f840a2d04a67ccf48d46e8bf550f1329c74ea51eacf23d2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/TransportProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.Transport`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetTransport final : public haylen::net::TransportProvider {
  public:
    struct Answers {
        std::function<haylen::net::PeerClient(haylen::net::PeerClient::Role role, const haylen::core::Variant& options)> open;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::PeerClient open(haylen::net::PeerClient::Role role, const haylen::core::Variant& options) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(role, options);
        }
        return {};
    }
};

} // namespace haylen::test
