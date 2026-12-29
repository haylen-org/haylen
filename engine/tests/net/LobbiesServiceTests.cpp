#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/net/ConnectTokensClient.hpp"
#include "haylen/net/KeyPair.hpp"
#include "haylen/net/LobbiesClient.hpp"
#include "haylen/net/LobbyClient.hpp"
#include "haylen/net/LobbyConnectionClient.hpp"
#include "haylen/net/LobbyServerClient.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/MatchmakersClient.hpp"
#include "haylen/net/Peer.hpp"
#include "support/ContractFailure.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::net {

// Plugins of every language serve the lobbies of a game and join them through `haylen.net.Lobbies`, over a network inside the process.
class LobbiesServiceTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 0.01;

    void SetUp() override {
        fixture.frames(1);
    }

    [[nodiscard]] static std::span<const std::byte> bytesOf(std::string_view text) {
        return std::as_bytes(std::span(text));
    }

    [[nodiscard]] static std::string textOf(std::span<const std::byte> bytes) {
        return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }

    template <typename Condition> [[nodiscard]] bool playUntil(Condition condition) {
        // clang-format off
        return fixture.frameUntil([&] {
            network->advance(kStep);
            return condition();
        });
        // clang-format on
    }

    std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    test::EngineFixture fixture;
    std::vector<std::string> heard;
};

TEST_F(LobbiesServiceTest, APlayerOfAPluginHostsALobbyOnTheServerOfAPlugin) {
    const auto lobbies = fixture.engine().getClient<LobbiesClient>();
    const auto matchmakers = fixture.engine().getClient<MatchmakersClient>();
    const LobbyServerClient server = lobbies.openServer({.maxMembers = 4});
    server.addPeer(network->addPeer(Peer::Role::Server).take());
    const LobbyConnectionClient connection = lobbies.connect("my-game.Lobbies", network->addPeer(Peer::Role::Client).take(), {.playerName = "Ana", .relayedOnly = true});
    EXPECT_EQ(connection.getState(), LobbyConnectionClient::State::Connecting);

    // clang-format off
    const LobbyClient lobby = matchmakers.find("my-game.Lobbies").hostLobby(core::ContractCallback::make<LobbyClient::Event>([this](const LobbyClient::Event& event) {
        heard.push_back(std::string(core::EnumNames<LobbyClient::EventKind>::name(event.kind)) + " " + std::string(event.name));
    }), {.maxMembers = 2});
    // clang-format on
    ASSERT_TRUE(playUntil([this] { return heard.size() == 3; }));
    EXPECT_EQ(heard, (std::vector<std::string>{"entered ", "ownerChanged ", "joined Ana"}));
    EXPECT_EQ(connection.getState(), LobbyConnectionClient::State::Open);
    EXPECT_EQ(server.getStats().players, 1U);
    EXPECT_EQ(server.getStats().lobbies, 1U);

    // The holder of the lobby hears that it closed as the connection goes, whose name is then free again.
    connection.release();
    EXPECT_EQ(heard.back(), "closed ");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(matchmakers.find("my-game.Lobbies")); }), "notFound");
    lobby.release();
    server.release();
}

TEST_F(LobbiesServiceTest, RefusesANameAPeerAndOptionsThatItCannotUse) {
    const auto lobbies = fixture.engine().getClient<LobbiesClient>();
    const Peer host = network->addPeer(Peer::Role::Server);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(lobbies.openServer({.maxRequestsPerSecond = 1.0})); }), "invalid");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(lobbies.connect("my-game.Lobbies", LocalNetwork::create({})->addPeer(Peer::Role::Server).take(), {})); }), "invalid");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(lobbies.connect("lobbies", network->addPeer(Peer::Role::Client).take(), {})); }), "invalid");
    const LobbyServerClient server = lobbies.openServer({});
    EXPECT_EQ(test::ContractFailure::codeOf([&] { server.addPeer(network->addPeer(Peer::Role::Client).take()); }), "invalid");
    server.release();
}

// A backend in a plugin signs the tokens of its servers through `haylen.net.ConnectTokens`.
TEST_F(LobbiesServiceTest, ABackendOfAPluginSignsTokensThatItsPublicKeyVerifies) {
    const auto tokens = fixture.engine().getClient<ConnectTokensClient>();
    const KeyPair first = tokens.makeKeyPair();
    const std::vector<std::byte> secretKey(first.secretKey.begin(), first.secretKey.end());
    const std::vector<std::byte> publicKey(first.publicKey.begin(), first.publicKey.end());
    const std::span<const std::byte> answer = tokens.sign(secretKey, {.server = "eu-1", .expiresIn = 30.0, .data = bytesOf("account-7")});
    const std::vector<std::byte> token(answer.begin(), answer.end());

    const ConnectTokensClient::Claims claims = tokens.verify(token, publicKey);
    EXPECT_EQ(claims.server, "eu-1");
    EXPECT_EQ(textOf(claims.data), "account-7");

    const KeyPair other = tokens.makeKeyPair();
    const std::vector<std::byte> otherKey(other.publicKey.begin(), other.publicKey.end());
    EXPECT_FALSE(std::ranges::equal(publicKey, otherKey));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(tokens.verify(token, otherKey)); }), "tokenInvalid");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(tokens.verify(token, bytesOf("short"))); }), "invalid");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(tokens.sign(secretKey, {.server = "eu-1"})); }), "invalid");
}

} // namespace haylen::net
