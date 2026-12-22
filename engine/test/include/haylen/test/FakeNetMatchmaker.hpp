// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `7bb18652628ed67ea9d78babfb3b4dbb5cce825dc9fc51f7b3b68d29bd94de49`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/net/MatchmakerProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.net.Matchmaker`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetMatchmaker final : public haylen::net::MatchmakerProvider {
  public:
    struct Answers {
        std::function<haylen::net::LobbyClient(HaylenCallback events, const haylen::net::MatchmakerClient::LobbyOptions& options)> hostLobby;
        std::function<haylen::net::LobbyClient(std::string_view lobby, HaylenCallback events)> joinLobby;
        std::function<void(const haylen::core::Variant& filter, HaylenCallback done)> findLobbies;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::LobbyClient hostLobby(HaylenCallback events, const haylen::net::MatchmakerClient::LobbyOptions& options) override {
        calls.emplace_back("hostLobby");
        if (answers.hostLobby) {
            return answers.hostLobby(events, options);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }

    [[nodiscard]] haylen::net::LobbyClient joinLobby(std::string_view lobby, HaylenCallback events) override {
        calls.emplace_back("joinLobby");
        if (answers.joinLobby) {
            return answers.joinLobby(lobby, events);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }

    void findLobbies(const haylen::core::Variant& filter, HaylenCallback done) override {
        calls.emplace_back("findLobbies");
        if (answers.findLobbies) {
            answers.findLobbies(filter, done);
            return;
        }
        haylen::core::ContractCallback(done).release();
    }
};

} // namespace haylen::test
