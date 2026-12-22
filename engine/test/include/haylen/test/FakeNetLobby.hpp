// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `94b20e47646a800ee6ca43d4bdeba85c2eacb09e8a5675b440e1d5b10aff82b5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/LobbyProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.Lobby`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetLobby final : public haylen::net::LobbyProvider {
  public:
    struct Answers {
        std::function<void(const haylen::core::Variant& data)> setData;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setData(const haylen::core::Variant& data) override {
        calls.emplace_back("setData");
        if (answers.setData) {
            answers.setData(data);
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
