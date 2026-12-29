// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `81958cd61761e4960e605ded2b367647d19244283d1f7c67b1510fea27067b94`.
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
        std::function<haylen::net::LobbyClient(std::string_view lobby, HaylenCallback events, const haylen::net::MatchmakerClient::JoinOptions& options)> joinLobby;
        std::function<haylen::net::LobbyClient(const haylen::core::Variant& filter, HaylenCallback events, const haylen::net::MatchmakerClient::LobbyOptions& options)> joinOrHostLobby;
        std::function<void(const haylen::net::MatchmakerClient::SearchOptions& options, HaylenCallback done)> findLobbies;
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

    [[nodiscard]] haylen::net::LobbyClient joinLobby(std::string_view lobby, HaylenCallback events, const haylen::net::MatchmakerClient::JoinOptions& options) override {
        calls.emplace_back("joinLobby");
        if (answers.joinLobby) {
            return answers.joinLobby(lobby, events, options);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }

    [[nodiscard]] haylen::net::LobbyClient joinOrHostLobby(const haylen::core::Variant& filter, HaylenCallback events, const haylen::net::MatchmakerClient::LobbyOptions& options) override {
        calls.emplace_back("joinOrHostLobby");
        if (answers.joinOrHostLobby) {
            return answers.joinOrHostLobby(filter, events, options);
        }
        haylen::core::ContractCallback(events).release();
        return {};
    }

    void findLobbies(const haylen::net::MatchmakerClient::SearchOptions& options, HaylenCallback done) override {
        calls.emplace_back("findLobbies");
        if (answers.findLobbies) {
            answers.findLobbies(options, done);
            return;
        }
        haylen::core::ContractCallback(done).release();
    }
};

} // namespace haylen::test
