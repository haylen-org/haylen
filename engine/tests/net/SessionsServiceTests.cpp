#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "PartiesPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "haylen/net/SessionClient.hpp"
#include "haylen/net/SessionsClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::net {

// Plugins of every language open the sessions of the engine through `haylen.net.Sessions` and share peers with the app through `haylen.net.Peers`, such as the parties of a plugin of C, whose sockets stay on this machine.
class SessionsServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        partiesObject = fixture.engine().findObject(core::Names::intern(TEST_PARTIES_SERVICE));
    }

    [[nodiscard]] const TestPartiesTable& getParties() const {
        return *static_cast<const TestPartiesTable*>(partiesObject.table);
    }

    [[nodiscard]] NetPlugin& getNet() {
        return fixture.engine().getService<NetPlugin>();
    }

    [[nodiscard]] HaylenResult greet(std::string_view peer, std::uint32_t player) {
        return getParties().greet(partiesObject.self, core::ContractValues::toC(peer), player, &failure);
    }

    // Plays a party of the plugin until its client heard the answer of its server.
    void playParty(bool webSocket) {
        ASSERT_EQ(getParties().host(partiesObject.self, webSocket, &failure), HAYLEN_RESULT_OK) << message;
        HaylenResult played = HAYLEN_RESULT_OK;
        // clang-format off
        const bool answered = fixture.frameUntil([&] {
            played = getParties().play(partiesObject.self, &failure);
            return played != HAYLEN_RESULT_OK || getParties().isAnswered(partiesObject.self);
        });
        // clang-format on
        ASSERT_EQ(played, HAYLEN_RESULT_OK) << message;
        ASSERT_TRUE(answered) << "The client of the plugin heard no answer.";
    }

    // Returns the result of a call that fails and keeps its sentence.
    [[nodiscard]] HaylenResult refusalOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            message = error.what();
            return error.getResult();
        }

        ADD_FAILURE() << "The call passed.";
        return HAYLEN_RESULT_OK;
    }

    static void keep(void* user, HaylenString text, HaylenString) {
        static_cast<std::string*>(user)->assign(text.data, text.size);
    }

    static void keepFailure(void* user, const void* item) {
        const auto event = SessionClient::Event::fromC(*static_cast<const HaylenNetSessionEvent*>(item));
        if (event.kind == SessionClient::EventKind::Failed) {
            static_cast<std::string*>(user)->assign(event.message);
        }
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-parties", .entry = &haylen_plugin_c_parties}}}};
    HaylenObject partiesObject{};
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(SessionsServiceTest, APluginPassesMessagesBetweenAServerAndAClientOverUdp) {
    playParty(false);
}

TEST_F(SessionsServiceTest, APluginPassesMessagesBetweenAServerAndAClientOverWebSockets) {
    playParty(true);
}

// The plugin goes on over the peer of its party while the app holds and lets go of what it found, and the peer that the app holds ends as the plugin shares it no more.
TEST_F(SessionsServiceTest, TheAppFindsThePeerThatAPluginShares) {
    EXPECT_FALSE(getNet().findSharedPeer(TEST_PARTIES_HOST).has_value());
    ASSERT_NO_FATAL_FAILURE(playParty(true));
    getNet().findSharedPeer(TEST_PARTIES_HOST).reset();

    const std::optional<Peer> host = getNet().findSharedPeer(TEST_PARTIES_HOST);
    ASSERT_TRUE(host.has_value());
    EXPECT_EQ(host->getRole(), Peer::Role::Server);
    constexpr std::uint32_t kClient = 2;
    EXPECT_GT(host->getStats(kClient).sentBytes, 0U);

    getParties().leave(partiesObject.self);
    EXPECT_FALSE(getNet().findSharedPeer(TEST_PARTIES_HOST).has_value());
    EXPECT_EQ(refusalOf([&] { host->send(kClient, Peer::Channel::ReliableOrdered, {}); }), HAYLEN_RESULT_FAILED);
}

TEST_F(SessionsServiceTest, APluginSendsOverThePeerThatTheAppSharesUntilThePeerCloses) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    const Peer server = network->addPeer(Peer::Role::Server);
    std::optional<Peer> client = getNet().getPeerWatch().watch(network->addPeer(Peer::Role::Client));
    static_cast<void>(getNet().addSharedPeer("test-game.Match", *client));
    ASSERT_EQ(greet("test-game.Match", server.getLocalPlayer()), HAYLEN_RESULT_OK) << message;

    network->advance(0.1);
    std::size_t received = 0;
    server.receive([&received](const Peer::Event& event) { received += event.data.size(); });
    EXPECT_EQ(received, std::string_view("Hello.").size());

    client.reset();
    EXPECT_EQ(greet("test-game.Match", server.getLocalPlayer()), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(message, R"(No shared peer is named "test-game.Match". The app or a plugin shares it first.)");
}

// A connection that nobody answers reaches the plugin as an event with its reason, while options that no session takes are refused at once.
TEST_F(SessionsServiceTest, TellsAPluginWhyASessionFails) {
    const auto sessions = fixture.engine().getClient<SessionsClient>();
    EXPECT_EQ(refusalOf([&] { static_cast<void>(sessions.openUdp({.role = Peer::Role::Member})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refusalOf([&] { static_cast<void>(sessions.openUdp({.role = Peer::Role::Client, .port = 7400})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refusalOf([&] { static_cast<void>(sessions.openWebSocket({.role = Peer::Role::Client, .url = "http://127.0.0.1"})); }), HAYLEN_RESULT_INVALID);

    const SessionClient session = sessions.openWebSocket({.role = Peer::Role::Client, .url = "ws://127.0.0.1:1"});
    EXPECT_EQ(refusalOf([&] { session.connect(2); }), HAYLEN_RESULT_UNSUPPORTED);
    const Peer peer(session.addPeer());
    std::string reason;
    // clang-format off
    static_cast<void>(fixture.frameUntil([&] {
        session.receive({.write = &keepFailure, .user = &reason});
        return !reason.empty();
    }));
    // clang-format on
    EXPECT_FALSE(reason.empty());
    session.release();
}

} // namespace haylen::net
