// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `32f2445016db8def4d082ee7276ac8da8b43a152f12c576f43db3d78fb456c96`.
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
        std::function<std::span<const std::byte>(const haylen::net::ConnectTokensClient::TokenOptions& options, std::span<const std::byte> secretKey)> sign;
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

    [[nodiscard]] std::span<const std::byte> sign(const haylen::net::ConnectTokensClient::TokenOptions& options, std::span<const std::byte> secretKey) override {
        calls.emplace_back("sign");
        if (answers.sign) {
            return answers.sign(options, secretKey);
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
