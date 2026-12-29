// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `e2a4df2bd81d92250c7b3ca9d275f13c081a08315bad9d7757ea6d6e082d56a4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/ConnectTokensProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.ConnectTokens`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetConnectTokens final : public haylen::net::ConnectTokensProvider {
  public:
    struct Answers {
        std::function<haylen::net::KeyPair()> makeKeys;
        std::function<std::span<const std::byte>(std::span<const std::byte> secretKey, const haylen::net::ConnectTokensClient::TokenOptions& options)> sign;
        std::function<haylen::net::ConnectTokensClient::Claims(std::span<const std::byte> token, std::span<const std::byte> publicKey)> verify;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::KeyPair makeKeys() override {
        calls.emplace_back("makeKeys");
        if (answers.makeKeys) {
            return answers.makeKeys();
        }
        return {};
    }

    [[nodiscard]] std::span<const std::byte> sign(std::span<const std::byte> secretKey, const haylen::net::ConnectTokensClient::TokenOptions& options) override {
        calls.emplace_back("sign");
        if (answers.sign) {
            return answers.sign(secretKey, options);
        }
        return {};
    }

    [[nodiscard]] haylen::net::ConnectTokensClient::Claims verify(std::span<const std::byte> token, std::span<const std::byte> publicKey) override {
        calls.emplace_back("verify");
        if (answers.verify) {
            return answers.verify(token, publicKey);
        }
        return {};
    }
};

} // namespace haylen::test
