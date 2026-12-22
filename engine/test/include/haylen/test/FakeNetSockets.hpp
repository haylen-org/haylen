// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `158f791a91af22f7533c8832ac7f7bb88706c431f77c902372e2d87dd31400f7`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/SocketsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.Sockets`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetSockets final : public haylen::net::SocketsProvider {
  public:
    struct Answers {
        std::function<std::uint64_t()> getOpenSocketCount;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t getOpenSocketCount() noexcept override {
        calls.emplace_back("getOpenSocketCount");
        if (answers.getOpenSocketCount) {
            return answers.getOpenSocketCount();
        }
        return {};
    }
};

} // namespace haylen::test
