// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `e2650b7aa7bb3a9854e46cd30bc666c09a1ae2a85bc0107ced1bf29a15183365`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/LobbyServerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.LobbyServer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetLobbyServer final : public haylen::net::LobbyServerProvider {
  public:
    struct Answers {
        std::function<void(haylen::net::PeerClient peer)> addPeer;
        std::function<haylen::net::LobbyServerClient::Stats()> getStats;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void addPeer(haylen::net::PeerClient peer) override {
        calls.emplace_back("addPeer");
        if (answers.addPeer) {
            answers.addPeer(peer);
        }
    }

    [[nodiscard]] haylen::net::LobbyServerClient::Stats getStats() noexcept override {
        calls.emplace_back("getStats");
        if (answers.getStats) {
            return answers.getStats();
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
