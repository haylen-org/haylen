// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `e1cfbc6dd0cc5def23ccbc1f27eca70ab81307cabaca31591b3a0395f8ef4f1f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/LobbyConnectionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.LobbyConnection`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetLobbyConnection final : public haylen::net::LobbyConnectionProvider {
  public:
    struct Answers {
        std::function<haylen::net::LobbyConnectionClient::State()> getState;
        std::function<std::string_view()> getMessage;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::LobbyConnectionClient::State getState() noexcept override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState();
        }
        return {};
    }

    [[nodiscard]] std::string_view getMessage() noexcept override {
        calls.emplace_back("getMessage");
        if (answers.getMessage) {
            return answers.getMessage();
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
