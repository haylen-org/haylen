// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `2b8396ab9f1ab8cb29c7a2d6f9573e97609ee7c1d5a2219ded6f8152eca75014`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/net/LobbiesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.net.Lobbies`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNetLobbies final : public haylen::net::LobbiesProvider {
  public:
    struct Answers {
        std::function<haylen::net::LobbyConnectionClient(std::string_view name, haylen::net::PeerClient peer, const haylen::net::LobbiesClient::ConnectOptions& options)> connect;
        std::function<haylen::net::LobbyServerClient(const haylen::net::LobbiesClient::ServerOptions& options)> openServer;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::net::LobbyConnectionClient connect(std::string_view name, haylen::net::PeerClient peer, const haylen::net::LobbiesClient::ConnectOptions& options) override {
        calls.emplace_back("connect");
        if (answers.connect) {
            return answers.connect(name, peer, options);
        }
        return {};
    }

    [[nodiscard]] haylen::net::LobbyServerClient openServer(const haylen::net::LobbiesClient::ServerOptions& options) override {
        calls.emplace_back("openServer");
        if (answers.openServer) {
            return answers.openServer(options);
        }
        return {};
    }
};

} // namespace haylen::test
