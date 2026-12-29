#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/AuthenticatorClient.hpp"
#include "haylen/net/AuthenticatorsClient.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/Lobby.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/MatchmakersClient.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/TransportsClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/HeldAuthenticator.hpp"
#include "support/LocalTransport.hpp"
#include "support/MemoryMatchmaker.hpp"
#include "support/Owners.hpp"
#include "support/TestApplication.hpp"

namespace haylen::net {

// Plugins add their transports, matchmakers and authenticators by name through `haylen.net.Transports`, `haylen.net.Matchmakers` and `haylen.net.Authenticators`, and the app reaches each one by its name, so a game swaps the network of a store for another without changing.
class NetworkExtensionsTest : public ::testing::Test {
  protected:
    NetworkExtensionsTest() {
        fixture.frames(1);
    }

    [[nodiscard]] NetPlugin& getNet() {
        return fixture.engine().getService<NetPlugin>();
    }

    // Returns the result of the call, which must fail with a contract error, and keeps its sentence.
    [[nodiscard]] HaylenResult refusalOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            sentence = error.what();
            return error.getResult();
        }

        ADD_FAILURE() << "The call passed.";
        return HAYLEN_RESULT_OK;
    }

    // The kinds of the events that the lobby reports, each with its member after a colon when it names one.
    // The code and the sentence of the failure of a lobby.
    [[nodiscard]] static std::string describeFailure(const Lobby& lobby) {
        const std::optional<Failure> failure = lobby.getFailure();
        return failure ? std::format("{}: {}", core::EnumNames<Failure::Code>::name(failure->code), failure->message) : std::string();
    }

    [[nodiscard]] static std::vector<std::string> describe(Lobby& lobby) {
        std::vector<std::string> kinds;
        // clang-format off
        lobby.receive([&kinds](const Lobby::Event& event) {
            const std::string kind(core::EnumNames<Lobby::EventKind>::name(event.kind));
            kinds.push_back(event.member.empty() ? kind : kind + ":" + event.member);
        });
        // clang-format on
        return kinds;
    }

    // A plugin that adds the lobbies of a store and lets go of them in its stop, as the plugin of a store does, which comes before the stop of the network plugin that it requires.
    class StorePlugin final : public core::Plugin {
      public:
        explicit StorePlugin(std::optional<std::size_t>& places) noexcept : placesLeft(places) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test-store");
            definition.setName("Test Store");
            definition.require(MatchmakersClient::kName, matchmakers);
        }

        void start(core::Engine& engine) override {
            owner = engine.getClient<core::LifetimesClient>().create({.parent = 0, .next = nullptr});
            MatchmakersClient(matchmakers).add("test-store.Lobbies", store->getClient(), owner);
        }

        void stop(core::Engine& engine) override {
            engine.getClient<core::LifetimesClient>().end(owner);
            placesLeft = store->getPlaceCount();
            store.reset();
        }

      private:
        std::optional<std::size_t>& placesLeft;
        HaylenObject matchmakers{};
        HaylenOwner owner = 0;
        std::unique_ptr<test::MemoryMatchmaker> store = std::make_unique<test::MemoryMatchmaker>();
    };

    // The places that the lobbies of the store still held as its plugin stopped.
    std::optional<std::size_t> placesLeft;
    // clang-format off
    test::EngineFixture fixture{{}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        set.add(std::make_unique<StorePlugin>(placesLeft));
    })};
    // clang-format on
    std::string sentence;
};

TEST_F(NetworkExtensionsTest, OpensThePeersOfATransportThatAPluginAddedByName) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    test::LocalTransport carried(network);
    core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const TransportsClient transports = fixture.engine().getClient<TransportsClient>();
    transports.add("test.Local", carried.getClient(), owner);

    {
        const core::Variant options = core::Variant::fromMap({{"region", core::Variant::fromString("south")}});
        const Peer server = getNet().openPeer("test.Local", Peer::Role::Server, options);
        EXPECT_EQ(carried.getLastOptions(), options);
        const Peer client = getNet().openPeer("test.Local", Peer::Role::Client, core::Variant());
        network->advance(0.1);

        std::vector<std::uint32_t> joined;
        server.receive([&joined](const Peer::Event& event) { joined.push_back(event.player); });
        EXPECT_EQ(joined, std::vector<std::uint32_t>{client.getLocalPlayer()});

        const std::array<std::byte, 2> input{std::byte{1}, std::byte{2}};
        client.send(server.getLocalPlayer(), Peer::Channel::ReliableOrdered, input);
        network->advance(0.1);
        std::size_t received = 0;
        server.receive([&received](const Peer::Event& event) { received += event.data.size(); });
        EXPECT_EQ(received, input.size());
    }

    EXPECT_EQ(carried.getReleased(), 2U);
    EXPECT_EQ(refusalOf([&] { static_cast<void>(getNet().openPeer("test.Local", Peer::Role::Server, core::Variant::fromInteger(1))); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(sentence, "The local transport takes a map of options.");

    lifetimes.end(owner);
    EXPECT_EQ(refusalOf([&] { static_cast<void>(getNet().openPeer("test.Local", Peer::Role::Server, core::Variant())); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(sentence, R"(No transport is named "test.Local". Add the plugin that provides it to the app.)");
    transports.add("test.Local", carried.getClient(), test::Owners::make(fixture.engine()));
    EXPECT_EQ(transports.find("test.Local").getObject().self, carried.getObject().self);
}

// The peer of the transport goes back while its provider lives, and the holder of the peer hears what it still held and every player leave.
TEST_F(NetworkExtensionsTest, EndsThePeersOfATransportThatLeaves) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    test::LocalTransport carried(network);
    const TransportsClient transports = fixture.engine().getClient<TransportsClient>();
    const HaylenHandle added = transports.add("test.Local", carried.getClient(), test::Owners::make(fixture.engine()));
    std::optional<Peer> server = getNet().openPeer("test.Local", Peer::Role::Server, core::Variant());
    const std::uint32_t local = server->getLocalPlayer();
    const Peer first = network->addPeer(Peer::Role::Client);
    network->advance(0.1);

    std::vector<std::string> heard;
    // clang-format off
    const auto read = [&heard, &server] {
        heard.clear();
        server->receive([&heard](const Peer::Event& event) {
            heard.push_back(std::format("{}:{}:{}", core::EnumNames<Peer::EventKind>::name(event.kind), event.player, event.data.size()));
        });
    };
    // clang-format on
    read();
    ASSERT_EQ(heard, std::vector<std::string>{std::format("joined:{}:0", first.getLocalPlayer())});

    const std::array<std::byte, 2> input{std::byte{1}, std::byte{2}};
    first.send(local, Peer::Channel::ReliableOrdered, input);
    const Peer second = network->addPeer(Peer::Role::Client);
    network->advance(0.1);
    transports.remove(added);
    EXPECT_EQ(carried.getReleased(), 1U);
    EXPECT_EQ(server->getLocalPlayer(), local);
    EXPECT_EQ(server->getRole(), Peer::Role::Server);
    EXPECT_EQ(refusalOf([&] { server->send(first.getLocalPlayer(), Peer::Channel::ReliableOrdered, input); }), HAYLEN_RESULT_FAILED);
    EXPECT_EQ(sentence, "The transport of the peer left the app, so the peer sends nothing more.");

    read();
    std::ranges::sort(heard);
    std::vector<std::string> expected{std::format("received:{}:2", first.getLocalPlayer()), std::format("joined:{}:0", second.getLocalPlayer()), std::format("left:{}:0", first.getLocalPlayer()), std::format("left:{}:0", second.getLocalPlayer())};
    std::ranges::sort(expected);
    EXPECT_EQ(heard, expected);
    read();
    EXPECT_TRUE(heard.empty());
    server.reset();
    EXPECT_EQ(carried.getReleased(), 1U);
}

// One entry holds a name at a time, and the name of an entry that left is free again.
TEST_F(NetworkExtensionsTest, RefusesANameWithoutItsPluginAndANameThatAnotherEntryHolds) {
    test::MemoryMatchmaker first;
    test::MemoryMatchmaker second;
    const MatchmakersClient matchmakers = fixture.engine().getClient<MatchmakersClient>();

    EXPECT_EQ(refusalOf([&] { matchmakers.add("lobbies", first.getClient(), test::Owners::make(fixture.engine())); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(sentence, R"(The matchmaker "lobbies" needs a name that starts with the id of its plugin and a dot, such as "store-network.Lobbies".)");

    const HaylenHandle added = matchmakers.add("test.Lobbies", first.getClient(), test::Owners::make(fixture.engine()));
    EXPECT_EQ(refusalOf([&] { matchmakers.add("test.Lobbies", second.getClient(), test::Owners::make(fixture.engine())); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(sentence, R"(The matchmaker "test.Lobbies" was already added. Each name holds one matchmaker.)");
    EXPECT_EQ(matchmakers.find("test.Lobbies").getObject().self, first.getObject().self);

    matchmakers.remove(added);
    EXPECT_EQ(refusalOf([&] { matchmakers.remove(added); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(refusalOf([&] { static_cast<void>(matchmakers.find("test.Lobbies")); }), HAYLEN_RESULT_NOT_FOUND);
    matchmakers.add("test.Lobbies", second.getClient(), test::Owners::make(fixture.engine()));
    EXPECT_EQ(matchmakers.find("test.Lobbies").getObject().self, second.getObject().self);
}

TEST_F(NetworkExtensionsTest, HostsFindsAndJoinsTheLobbiesOfAMatchmaker) {
    test::MemoryMatchmaker matchmaker;
    fixture.engine().getClient<MatchmakersClient>().add("test.Lobbies", matchmaker.getClient(), test::Owners::make(fixture.engine()));
    const core::Variant data = core::Variant::fromMap({{"mode", core::Variant::fromString("race")}});

    const std::shared_ptr<Lobby> host = getNet().hostLobby("test.Lobbies", {.maxMembers = 2, .visibility = Lobby::Visibility::Public, .data = data});
    EXPECT_EQ(host->getState(), Lobby::State::Entered);
    EXPECT_EQ(host->getId(), "room-1");
    EXPECT_EQ(host->getInviteCode(), "CODE1");
    EXPECT_EQ(host->getOwner(), "player-1");
    EXPECT_EQ(host->getLocalMember(), "player-1");
    EXPECT_EQ(host->getMaxMembers(), 2U);
    EXPECT_EQ(host->getData(), data);
    EXPECT_EQ(describe(*host), (std::vector<std::string>{"entered:player-1", "ownerChanged:player-1", "joined:player-1"}));

    std::vector<std::string> found;
    core::LifetimeSource search;
    // clang-format off
    getNet().findLobbies("test.Lobbies", {.filter = core::Variant::fromMap({{"mode", core::Variant::fromString("race")}})}, search.getLifetime(), [&found](const MatchmakerClient::Found& answer) {
        for (const HaylenNetMatchmakerLobbyInfo& item : answer.lobbies) {
            found.emplace_back(MatchmakerClient::LobbyInfo::fromC(item).id);
        }
    });
    // clang-format on
    EXPECT_EQ(found, std::vector<std::string>{"room-1"});

    const std::shared_ptr<Lobby> guest = getNet().joinLobby("test.Lobbies", "CODE1", {});
    EXPECT_EQ(guest->getState(), Lobby::State::Entered);
    EXPECT_EQ(guest->getOwner(), "player-1");
    ASSERT_EQ(guest->getMembers().size(), 2U);
    EXPECT_EQ(guest->getMembers()[1].name, "Player 2");
    EXPECT_EQ(describe(*host), std::vector<std::string>{"joined:player-2"});
    static_cast<void>(describe(*guest));

    const std::shared_ptr<Lobby> late = getNet().joinLobby("test.Lobbies", "room-1", {});
    EXPECT_EQ(late->getState(), Lobby::State::Failed);
    EXPECT_EQ(describeFailure(*late), "lobbyFull: The lobby is full.");
    EXPECT_EQ(describe(*late), std::vector<std::string>{"failed"});

    const core::Variant started = core::Variant::fromMap({{"mode", core::Variant::fromString("race")}, {"started", core::Variant::fromBool(true)}});
    host->replaceData(started);
    EXPECT_EQ(guest->getData(), started);
    EXPECT_EQ(refusalOf([&] { guest->replaceData(data); }), HAYLEN_RESULT_FAILED);
    EXPECT_EQ(sentence, "Only the owner of the lobby changes its data.");

    host->close();
    EXPECT_EQ(host->getState(), Lobby::State::Closed);
    EXPECT_EQ(describe(*guest), (std::vector<std::string>{"dataChanged", "left:player-1", "ownerChanged:player-2"}));
    EXPECT_EQ(guest->getOwner(), "player-2");
    EXPECT_EQ(guest->getMembers().size(), 1U);
}

TEST_F(NetworkExtensionsTest, ClosesTheLobbiesOfAMatchmakerThatLeaves) {
    test::MemoryMatchmaker matchmaker;
    const MatchmakersClient matchmakers = fixture.engine().getClient<MatchmakersClient>();
    const HaylenHandle added = matchmakers.add("test.Lobbies", matchmaker.getClient(), test::Owners::make(fixture.engine()));
    const std::shared_ptr<Lobby> host = getNet().hostLobby("test.Lobbies", {});
    const std::shared_ptr<Lobby> guest = getNet().joinLobby("test.Lobbies", "CODE1", {});
    static_cast<void>(describe(*guest));

    matchmakers.remove(added);
    EXPECT_EQ(host->getState(), Lobby::State::Closed);
    EXPECT_EQ(guest->getState(), Lobby::State::Closed);
    EXPECT_EQ(describeFailure(*guest), "notOpen: The matchmaker of the lobby left the app.");
    EXPECT_EQ(describe(*guest).back(), "closed");
    EXPECT_EQ(matchmaker.getPlaceCount(), 0U);
}

// A lobby in a global of a script or in an object of the app lives on past the app, so it has to leave its matchmaker while the plugin of the matchmaker still holds it.
TEST_F(NetworkExtensionsTest, ClosesALobbyThatTheAppStillHoldsWhenItStops) {
    const std::shared_ptr<Lobby> held = getNet().hostLobby("test-store.Lobbies", {});
    EXPECT_EQ(held->getState(), Lobby::State::Entered);

    fixture.engine().stop();
    EXPECT_EQ(placesLeft, 0U);
    EXPECT_EQ(held->getState(), Lobby::State::Closed);
}

// A lobby that its holder lets go leaves, so the matchmaker keeps no place of a player that is gone.
TEST_F(NetworkExtensionsTest, LeavesTheLobbyOnceItsHolderLetsItGo) {
    test::MemoryMatchmaker matchmaker;
    fixture.engine().getClient<MatchmakersClient>().add("test.Lobbies", matchmaker.getClient(), test::Owners::make(fixture.engine()));
    std::shared_ptr<Lobby> lobby = getNet().joinLobby("test.Lobbies", "CODE9", {});
    EXPECT_EQ(lobby->getState(), Lobby::State::Failed);
    EXPECT_EQ(describeFailure(*lobby), "notFound: No lobby has this ID or invite code.");
    EXPECT_EQ(matchmaker.getPlaceCount(), 1U);

    lobby.reset();
    EXPECT_EQ(matchmaker.getPlaceCount(), 0U);
    EXPECT_EQ(refusalOf([&] { static_cast<void>(getNet().hostLobby("test.Lobbies", {.maxMembers = 0, .visibility = Lobby::Visibility::Private, .data = {}})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(matchmaker.getPlaceCount(), 0U);
}

// A sign-in answers its function while its owner lasts and never after.
TEST_F(NetworkExtensionsTest, SignsThePlayerInWhileTheOwnerLasts) {
    test::HeldAuthenticator authenticator;
    fixture.engine().getClient<AuthenticatorsClient>().add("test.Account", authenticator.getClient(), test::Owners::make(fixture.engine()));
    std::optional<std::string> account;
    std::string ticket;
    core::LifetimeSource owner;
    // clang-format off
    getNet().signIn("test.Account", core::Variant::fromMap({{"silent", core::Variant::fromBool(true)}}), owner.getLifetime(), [&account, &ticket](const AuthenticatorClient::SignIn& signIn) {
        account = std::string(signIn.account) + "/" + std::string(signIn.name);
        ticket.assign(reinterpret_cast<const char*>(signIn.ticket.data()), signIn.ticket.size());
    });
    // clang-format on
    EXPECT_EQ(authenticator.getWaitingCount(), 1U);
    EXPECT_EQ(authenticator.getLastOptions(), core::Variant::fromMap({{"silent", core::Variant::fromBool(true)}}));

    authenticator.answer(AuthenticatorClient::Outcome::SignedIn, "account-7", "Ana", "proof");
    EXPECT_EQ(account, "account-7/Ana");
    EXPECT_EQ(ticket, "proof");

    account.reset();
    core::LifetimeSource gone;
    getNet().signIn("test.Account", core::Variant(), gone.getLifetime(), [&account](const AuthenticatorClient::SignIn&) { account = "heard"; });
    gone.end();
    authenticator.answer(AuthenticatorClient::Outcome::SignedIn, "account-7", "Ana", "");
    EXPECT_FALSE(account.has_value());

    getNet().signOut("test.Account");
    EXPECT_EQ(authenticator.getSignOutCount(), 1U);
    EXPECT_EQ(refusalOf([&] { getNet().signOut("test.Missing"); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(sentence, R"(No authenticator is named "test.Missing". Add the plugin that provides it to the app.)");
}

// A sign-in fails once its authenticator leaves the app or lets the call go, so nobody waits for an account that never comes.
TEST_F(NetworkExtensionsTest, FailsTheSignInOfAnAuthenticatorThatNeverAnswers) {
    auto authenticator = std::make_unique<test::HeldAuthenticator>();
    const AuthenticatorsClient authenticators = fixture.engine().getClient<AuthenticatorsClient>();
    const HaylenHandle added = authenticators.add("test.Account", authenticator->getClient(), test::Owners::make(fixture.engine()));
    std::vector<std::string> failures;
    // clang-format off
    const auto hear = [&failures](const AuthenticatorClient::SignIn& signIn) {
        ASSERT_EQ(signIn.outcome, AuthenticatorClient::Outcome::Failed);
        failures.emplace_back(signIn.message);
    };
    // clang-format on

    getNet().signIn("test.Account", core::Variant(), {}, hear);
    authenticator->drop();
    ASSERT_TRUE(fixture.frameUntil([&failures] { return failures.size() == 1; }));
    EXPECT_EQ(failures.back(), R"(The authenticator "test.Account" gave no answer.)");

    getNet().signIn("test.Account", core::Variant(), {}, hear);
    authenticators.remove(added);
    ASSERT_TRUE(fixture.frameUntil([&failures] { return failures.size() == 2; }));
    EXPECT_EQ(failures.back(), R"(The authenticator "test.Account" was removed before it answered.)");

    authenticator.reset();
    fixture.frames(2);
    EXPECT_EQ(failures.size(), 2U);
}

} // namespace haylen::net
