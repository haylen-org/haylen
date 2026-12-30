#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/Lobby.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "haylen/net/LobbyServer.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/WebSocket.hpp"
#include "net/LobbyProtocol.hpp"
#include "net/PairedPeerConnections.hpp"
#include "net/PeerContractTest.hpp"
#include "net/PeerMembersContractTest.hpp"
#include "support/ContractFailure.hpp"
#include "support/LoopbackServer.hpp"

namespace haylen::net {

class LobbyConnectionTest : public ::testing::Test {
  public:
    // The peer of a server that names one address for every player that joins, as a transport of the internet does for the players behind one router.
    class AddressedPeer final : public PeerProvider {
      public:
        AddressedPeer(Peer value, std::string seenAddress) : peer(std::move(value)), address(std::move(seenAddress)) {}

        [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override {
            return peer->getLocalPlayer();
        }

        [[nodiscard]] Peer::Role getRole() noexcept override {
            return peer->getRole();
        }

        [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel channel) noexcept override {
            return peer->getMaxMessageSize(channel);
        }

        void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) override {
            peer->send(player, channel, data);
        }

        void receive(HaylenSink sink) noexcept override {
            // clang-format off
            peer->receive([this, sink](const Peer::Event& event) {
                Peer::Event seen = event;
                seen.address = event.kind == Peer::EventKind::Joined ? std::string_view(address) : std::string_view();
                const HaylenNetPeerEvent item = PeerClient::Event::toC(seen);
                sink.write(sink.user, &item);
            });
            // clang-format on
        }

        [[nodiscard]] Peer::Stats getStats(std::uint32_t player) override {
            return peer->getStats(player);
        }

        void disconnect(std::uint32_t player) override {
            peer->disconnect(player);
        }

        void release() noexcept override {
            peer.reset();
        }

      private:
        std::optional<Peer> peer;
        std::string address;
    };

    // The peer of a player whose network goes away and comes back, as the one of a session that joins again by itself.
    class RoamingPeer final : public PeerProvider {
      public:
        explicit RoamingPeer(std::shared_ptr<LocalNetwork> value) : network(std::move(value)), peer(network->addPeer(Peer::Role::Client)) {}

        // Loses the network, where the peer of a transport that brings a player back tells that it may return.
        void drop(bool mayReturn = false) {
            peer.reset();
            leaves.push_back(mayReturn);
        }

        // The server no longer takes the player back.
        void giveUp() {
            leaves.push_back(false);
        }

        void comeBack() {
            peer.emplace(network->addPeer(Peer::Role::Client));
        }

        [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override {
            return peer ? peer->getLocalPlayer() : 0;
        }

        [[nodiscard]] Peer::Role getRole() noexcept override {
            return Peer::Role::Client;
        }

        [[nodiscard]] std::uint64_t getMaxMessageSize(Peer::Channel) noexcept override {
            return network->getOptions().maxReliableSize;
        }

        void send(std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) override {
            peer.value().send(player, channel, data);
        }

        void receive(HaylenSink sink) noexcept override {
            for (const bool mayReturn : std::exchange(leaves, {})) {
                const HaylenNetPeerEvent item = PeerClient::Event::toC({.kind = Peer::EventKind::Left, .player = 1, .mayReturn = mayReturn});
                sink.write(sink.user, &item);
            }

            if (!peer) {
                return;
            }

            // clang-format off
            peer->receive([sink](const Peer::Event& event) {
                const HaylenNetPeerEvent item = PeerClient::Event::toC(event);
                sink.write(sink.user, &item);
            });
            // clang-format on
        }

        [[nodiscard]] Peer::Stats getStats(std::uint32_t player) override {
            return peer.value().getStats(player);
        }

        void disconnect(std::uint32_t player) override {
            peer.value().disconnect(player);
        }

        void release() noexcept override {
            peer.reset();
        }

      private:
        std::shared_ptr<LocalNetwork> network;
        std::optional<Peer> peer;
        std::vector<bool> leaves;
    };

    // A lobby server on two networks inside the process, as a server that pages and native apps reach by different transports, and the players that connect to it. Each step moves the time by 10 milliseconds, and a message takes 30 to the server while the direct connections of the players carry it in one step, so what goes directly overtakes what went through the server.
    class Venue final {
      public:
        static constexpr int kMaxSteps = 2000;
        static constexpr double kStep = 0.01;

        // The seconds that a message takes from a player of the second network to the server, and the address that the server sees the players of the first one at, which is empty for a transport that knows none.
        struct Setting {
            double secondLatency = 0.03;
            std::string address{};
        };

        explicit Venue(const LobbyServer::Options& options) : Venue(options, Setting{}) {}

        Venue(const LobbyServer::Options& options, const Setting& setting) : networks{LocalNetwork::create({.latency = 0.03}), LocalNetwork::create({.latency = setting.secondLatency})}, server(LobbyServer::create(options)) {
            addressed = std::make_unique<AddressedPeer>(networks.front()->addPeer(Peer::Role::Server), setting.address);
            server->addPeer(Peer(addressed->getClient()));
            server->addPeer(networks.back()->addPeer(Peer::Role::Server));
        }

        [[nodiscard]] std::shared_ptr<LobbyConnection> connect(const std::string& name, bool direct, std::size_t network = 0) {
            LobbyConnection::Options options{.playerName = name};
            if (direct) {
                options.peerConnections = peerConnections->getClient();
            }

            roaming.push_back(std::make_unique<RoamingPeer>(networks.at(network)));
            return connections.emplace_back(LobbyConnection::create(Peer(roaming.back()->getClient()), options));
        }

        // The network of a player goes away and comes back, which takes nothing from its direct connections.
        [[nodiscard]] RoamingPeer& getNetworkOf(const LobbyConnection& connection) const {
            const auto found = std::ranges::find_if(connections, [&connection](const std::shared_ptr<LobbyConnection>& held) { return held.get() == &connection; });
            return *roaming.at(static_cast<std::size_t>(found - connections.begin()));
        }

        // A client of the server that writes its bytes itself.
        [[nodiscard]] Peer addClient() const {
            return networks.front()->addPeer(Peer::Role::Client);
        }

        void step() {
            time += kStep;
            for (const std::shared_ptr<LocalNetwork>& network : networks) {
                network->advance(kStep);
            }

            static_cast<void>(server->update(time));
            for (const std::shared_ptr<LobbyConnection>& connection : connections) {
                static_cast<void>(connection->update(time));
            }

            peerConnections->step();
        }

        void run(int steps) {
            for (int index = 0; index < steps; ++index) {
                step();
            }
        }

        // Steps until the condition holds, and tells whether it did within the bound.
        [[nodiscard]] bool waitUntil(core::FunctionRef<bool()> condition) {
            for (int index = 0; index < kMaxSteps && !condition(); ++index) {
                step();
            }

            return condition();
        }

        // Steps until the player entered the lobby.
        [[nodiscard]] std::shared_ptr<Lobby> enter(std::shared_ptr<Lobby> lobby) {
            EXPECT_TRUE(waitUntil([&lobby] { return lobby->getState() == Lobby::State::Entered; })) << failureOf(*lobby);
            return lobby;
        }

        [[nodiscard]] std::shared_ptr<Lobby> host(LobbyConnection& connection, const Lobby::Options& options) {
            return enter(Lobby::host(connection.getMatchmaker(), options));
        }

        [[nodiscard]] std::shared_ptr<Lobby> join(LobbyConnection& connection, std::string_view lobby) {
            return enter(Lobby::join(connection.getMatchmaker(), lobby, {}));
        }

        [[nodiscard]] static Peer openPeer(LobbyConnection& connection, const Lobby& lobby, Peer::Role role) {
            return Peer(connection.getTransport().open(role, core::Variant::fromMap({{"lobby", core::Variant::fromString(lobby.getId())}})));
        }

        [[nodiscard]] LobbyServer& getServer() const noexcept {
            return *server;
        }

        // The service of the platform, whose connections the test cuts.
        [[nodiscard]] PairedPeerConnections& getPeerConnections() const noexcept {
            return *peerConnections;
        }

      private:
        std::vector<std::shared_ptr<LocalNetwork>> networks;
        std::unique_ptr<AddressedPeer> addressed;
        std::shared_ptr<PairedPeerConnections> peerConnections = std::make_shared<PairedPeerConnections>();
        std::shared_ptr<LobbyServer> server;
        std::vector<std::unique_ptr<RoamingPeer>> roaming;
        std::vector<std::shared_ptr<LobbyConnection>> connections;
        double time = 0.0;
    };

    // The peers of the members of one lobby as a transport of the contract suites, through the server alone or with the direct connections open.
    template <bool Direct> class Harness final : public PeerMembersHarness {
      public:
        [[nodiscard]] std::string_view getName() const noexcept override {
            return Direct ? "LobbyConnectionDirect" : "LobbyConnection";
        }

        [[nodiscard]] std::vector<Peer> startServer(std::size_t clients) override {
            return start(clients + 1, Peer::Role::Server, Peer::Role::Client);
        }

        [[nodiscard]] std::vector<Peer> startMembers(std::size_t count) override {
            return start(count, Peer::Role::Member, Peer::Role::Member);
        }

        void step() override {
            venue.step();
        }

      private:
        // The steps in which every direct connection opens.
        static constexpr int kOpeningSteps = 100;

        [[nodiscard]] std::vector<Peer> start(std::size_t count, Peer::Role first, Peer::Role others) {
            std::vector<Peer> peers;
            for (std::size_t index = 0; index < count; ++index) {
                LobbyConnection& connection = *venue.connect({}, Direct, index % 2);
                lobbies.push_back(index == 0 ? venue.host(connection, {}) : venue.join(connection, lobbies.front()->getId()));
                peers.push_back(Venue::openPeer(connection, *lobbies.back(), index == 0 ? first : others));
            }

            venue.run(kOpeningSteps);
            for (std::size_t index = 1; index < count; ++index) {
                EXPECT_NE(peers[index].getStats(peers.front().getLocalPlayer()).relayed, Direct);
            }

            return peers;
        }

        Venue venue{{}};
        std::vector<std::shared_ptr<Lobby>> lobbies;
    };

    template <bool Direct> [[nodiscard]] static std::unique_ptr<PeerHarness> makeHarness() {
        return std::make_unique<Harness<Direct>>();
    }

    template <bool Direct> [[nodiscard]] static std::unique_ptr<PeerMembersHarness> makeMembersHarness() {
        return std::make_unique<Harness<Direct>>();
    }

  protected:
    // The code and the sentence of the failure of a lobby or a connection.
    template <typename Ended> [[nodiscard]] static std::string failureOf(const Ended& ended) {
        const std::optional<Failure> failure = ended.getFailure();
        return failure ? std::format("{}: {}", core::EnumNames<Failure::Code>::name(failure->code), failure->message) : std::string();
    }

    [[nodiscard]] static core::Variant modeOf(const std::string& mode, core::Variant level) {
        return core::Variant::fromMap({{"mode", core::Variant::fromString(mode)}, {"level", std::move(level)}});
    }

    [[nodiscard]] static core::Variant readyOf(bool ready) {
        return core::Variant::fromMap({{"ready", core::Variant::fromBool(ready)}});
    }

    [[nodiscard]] static std::vector<std::string> namesOf(const Lobby& lobby) {
        std::vector<std::string> names;
        for (const Lobby::Member& member : lobby.getMembers()) {
            names.push_back(member.name);
        }

        return names;
    }

    // What the lobby reported since the last call, each as its kind, the member and whether the member is connected.
    [[nodiscard]] static std::vector<std::string> newsOf(Lobby& lobby) {
        std::vector<std::string> news;
        // clang-format off
        lobby.receive([&news](const Lobby::Event& event) {
            const std::string state = event.kind == Lobby::EventKind::ConnectionChanged ? (event.connected ? " connected" : " away") : "";
            news.push_back(std::string(core::EnumNames<Lobby::EventKind>::name(event.kind)) + " " + event.member + state);
        });
        // clang-format on
        return news;
    }

    // The kinds and the players of what a peer heard since the last call besides messages, and its messages.
    [[nodiscard]] static std::vector<std::string> heardBy(const Peer& peer) {
        std::vector<PeerHarness::Received> events;
        PeerHarness::take(peer, events);
        std::vector<std::string> heard;
        for (const PeerHarness::Received& event : events) {
            const std::string player = std::to_string(event.player);
            heard.push_back(event.kind == Peer::EventKind::Received ? event.data : (event.kind == Peer::EventKind::Joined ? "joined " : "left ") + player);
        }

        return heard;
    }

    // Two members of one lobby whose peers reach each other directly, or through the server alone.
    struct Match {
        LobbyConnection& first;
        LobbyConnection& second;
        std::shared_ptr<Lobby> host;
        std::shared_ptr<Lobby> guest;
        Peer hostPeer;
        Peer guestPeer;
    };

    [[nodiscard]] static Match startMatch(Venue& venue, bool direct) {
        LobbyConnection& first = *venue.connect("Ana", direct);
        LobbyConnection& second = *venue.connect("Bruno", direct);
        std::shared_ptr<Lobby> host = venue.host(first, {});
        std::shared_ptr<Lobby> guest = venue.join(second, host->getId());
        Peer hostPeer = Venue::openPeer(first, *host, Peer::Role::Member);
        Peer guestPeer = Venue::openPeer(second, *guest, Peer::Role::Member);
        venue.run(100);
        EXPECT_NE(hostPeer.getStats(guestPeer.getLocalPlayer()).relayed, direct);
        EXPECT_NE(guestPeer.getStats(hostPeer.getLocalPlayer()).relayed, direct);
        for (const Peer* peer : {&hostPeer, &guestPeer}) {
            EXPECT_EQ(heardBy(*peer).size(), 1U);
        }

        static_cast<void>(newsOf(*host));
        static_cast<void>(newsOf(*guest));
        return {.first = first, .second = second, .host = std::move(host), .guest = std::move(guest), .hostPeer = std::move(hostPeer), .guestPeer = std::move(guestPeer)};
    }

    // Sends one numbered message each way over both reliable channels in each step.
    static void exchange(Venue& venue, const Match& match, int steps, std::vector<std::string>& sent) {
        for (int step = 0; step < steps; ++step) {
            for (const Peer::Channel channel : {Peer::Channel::ReliableOrdered, Peer::Channel::ReliableUnordered}) {
                match.hostPeer.send(match.guestPeer.getLocalPlayer(), channel, PeerHarness::bytesOf(std::to_string(sent.size())));
                match.guestPeer.send(match.hostPeer.getLocalPlayer(), channel, PeerHarness::bytesOf(std::to_string(sent.size())));
            }

            sent.push_back(std::to_string(sent.size()));
            venue.step();
        }
    }

    // Moves what the peer received to the ends of the lists of its two reliable channels, and fails for a player that left.
    static void collect(const Peer& peer, std::vector<std::string>& ordered, std::vector<std::string>& unordered) {
        std::vector<PeerHarness::Received> events;
        PeerHarness::take(peer, events);
        for (PeerHarness::Received& event : events) {
            ASSERT_EQ(event.kind, Peer::EventKind::Received);
            (event.channel == Peer::Channel::ReliableOrdered ? ordered : unordered).push_back(std::move(event.data));
        }
    }

    // A connection that writes the messages of the protocol itself.
    static void say(const Peer& client, const LobbyProtocol::Message& message) {
        core::ByteWriter writer;
        LobbyProtocol::write(writer, message);
        client.send(1, Peer::Channel::ReliableOrdered, writer.getBytes());
    }

    [[nodiscard]] static LobbyProtocol::Message greetingOf(const Peer& client) {
        LobbyProtocol::Message greeting;
        // clang-format off
        client.receive([&greeting](const Peer::Event& event) {
            if (event.kind != Peer::EventKind::Received) {
                return;
            }

            LobbyProtocol::Message message = LobbyProtocol::read(event.data);
            if (message.kind == LobbyProtocol::Kind::Greeted) {
                greeting = std::move(message);
            }
        });
        // clang-format on
        EXPECT_EQ(greeting.kind, LobbyProtocol::Kind::Greeted);
        return greeting;
    }

    // Changes the data of the lobby until its bytes pass what the smallest server carries for a player.
    static void flood(Lobby& lobby) {
        for (int index = 0; index < 1000; ++index) {
            lobby.replaceData(core::Variant::fromMap({{"text", core::Variant::fromString(std::string(1900, 'x'))}}));
        }
    }

    // Moves the messages of one channel that a peer received to the end of the list.
    static void take(const Peer& peer, Peer::Channel channel, std::vector<std::string>& messages) {
        std::vector<PeerHarness::Received> events;
        PeerHarness::take(peer, events);
        for (PeerHarness::Received& event : events) {
            EXPECT_NE(event.kind, Peer::EventKind::Left);
            if (event.kind == Peer::EventKind::Received && event.channel == channel) {
                messages.push_back(std::move(event.data));
            }
        }
    }
};

INSTANTIATE_TEST_SUITE_P(LobbyConnection, PeerContractTest, ::testing::Values(&LobbyConnectionTest::makeHarness<false>, &LobbyConnectionTest::makeHarness<true>));
INSTANTIATE_TEST_SUITE_P(LobbyConnection, PeerMembersContractTest, ::testing::Values(&LobbyConnectionTest::makeMembersHarness<false>, &LobbyConnectionTest::makeMembersHarness<true>));

TEST_F(LobbyConnectionTest, PlayersOfDifferentTransportsMeetByTheCodeThatOneTypes) {
    Venue venue({});
    LobbyConnection& first = *venue.connect("Ana", false, 0);
    LobbyConnection& second = *venue.connect("Bruno", false, 1);
    const std::shared_ptr<Lobby> host = venue.host(first, {.maxMembers = 2, .visibility = Lobby::Visibility::Private, .data = modeOf("race", core::Variant::fromInteger(3))});
    ASSERT_EQ(host->getInviteCode().size(), 6U);

    std::string typed = host->getInviteCode().substr(0, 3) + "-" + host->getInviteCode().substr(3);
    for (char& letter : typed) {
        letter = letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
    }

    const std::shared_ptr<Lobby> guest = venue.join(second, typed);
    EXPECT_TRUE(venue.waitUntil([&] { return namesOf(*host).size() == 2 && namesOf(*guest).size() == 2; }));
    EXPECT_EQ(guest->getId(), host->getId());
    EXPECT_EQ(namesOf(*host), (std::vector<std::string>{"Ana", "Bruno"}));
    EXPECT_EQ(namesOf(*guest), namesOf(*host));
    EXPECT_EQ(guest->getOwner(), host->getLocalMember());
    EXPECT_EQ(guest->getData(), host->getData());

    const core::Variant next = modeOf("tag", core::Variant::fromNumber(0.5));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { guest->replaceData(next); }), "failed");
    host->replaceData(next);
    EXPECT_TRUE(venue.waitUntil([&] { return guest->getData() == next; }));

    const std::shared_ptr<Lobby> late = Lobby::join(second.getMatchmaker(), "NOCODE", {});
    EXPECT_TRUE(venue.waitUntil([&] { return late->getState() == Lobby::State::Failed; }));
    EXPECT_EQ(failureOf(*late), "notFound: No lobby has this ID or invite code.");

    host->close();
    EXPECT_TRUE(venue.waitUntil([&] { return guest->getOwner() == guest->getLocalMember(); }));
    EXPECT_EQ(namesOf(*guest), std::vector<std::string>{"Bruno"});
    guest->close();
    EXPECT_TRUE(venue.waitUntil([&] { return venue.getServer().getStats().lobbies == 0; }));
}

TEST_F(LobbyConnectionTest, ShowsTheDataOfEachMemberToTheOthers) {
    Venue venue({});
    LobbyConnection& first = *venue.connect("Ana", false);
    LobbyConnection& second = *venue.connect("Bruno", false);
    const std::shared_ptr<Lobby> host = venue.host(first, {.memberData = readyOf(true)});
    const std::shared_ptr<Lobby> guest = venue.enter(Lobby::join(second.getMatchmaker(), host->getId(), {.memberData = readyOf(false)}));
    EXPECT_TRUE(venue.waitUntil([&] { return host->getMembers().size() == 2 && guest->getMembers().size() == 2; }));
    EXPECT_EQ(guest->getMembers()[0].data, readyOf(true));
    EXPECT_EQ(host->getMembers()[1].data, readyOf(false));
    static_cast<void>(newsOf(*host));

    guest->replaceMemberData(readyOf(true));
    venue.run(20);
    EXPECT_EQ(newsOf(*host), std::vector<std::string>{"memberDataChanged " + guest->getLocalMember()});
    EXPECT_EQ(host->getMembers()[1].data, readyOf(true));
    EXPECT_EQ(guest->getMembers()[1].data, readyOf(true));

    // What a player changes while it is away reaches the others once it is back.
    venue.getNetworkOf(second).drop();
    venue.run(20);
    guest->replaceMemberData(readyOf(false));
    venue.getNetworkOf(second).comeBack();
    EXPECT_TRUE(venue.waitUntil([&] { return host->getMembers()[1].data == readyOf(false); }));
}

// A removed player may come back by the invite, so only the lock keeps it out, and a player that is in keeps its place through a lost connection.
TEST_F(LobbyConnectionTest, TheOwnerRemovesAMemberAndLocksTheLobby) {
    Venue venue({.resumeWindow = 5.0});
    LobbyConnection& first = *venue.connect("Ana", false);
    LobbyConnection& second = *venue.connect("Bruno", false);
    LobbyConnection& third = *venue.connect("Caio", false);
    const std::shared_ptr<Lobby> host = venue.host(first, {});
    const std::shared_ptr<Lobby> guest = venue.join(second, host->getId());
    const std::shared_ptr<Lobby> stays = venue.join(third, host->getId());
    venue.run(20);
    static_cast<void>(newsOf(*stays));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { guest->removeMember(stays->getLocalMember()); }), "failed");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { guest->setLocked(true); }), "failed");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { host->removeMember(host->getLocalMember()); }), "notFound");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { host->removeMember("9"); }), "notFound");

    host->removeMember(guest->getLocalMember());
    venue.run(20);
    EXPECT_EQ(guest->getState(), Lobby::State::Closed);
    EXPECT_EQ(failureOf(*guest), "removed: The owner of the lobby removed the player.");
    EXPECT_EQ(second.getState(), LobbyConnection::State::Open);
    EXPECT_EQ(newsOf(*stays), std::vector<std::string>{"left " + guest->getLocalMember()});
    const std::shared_ptr<Lobby> back = venue.join(second, host->getInviteCode());
    host->removeMember(back->getLocalMember());
    host->setLocked(true);
    EXPECT_TRUE(venue.waitUntil([&] { return stays->isLocked(); }));

    const std::shared_ptr<Lobby> refused = Lobby::join(second.getMatchmaker(), host->getInviteCode(), {});
    const std::shared_ptr<Lobby> own = venue.enter(Lobby::joinOrHost(second.getMatchmaker(), {}, {}));
    EXPECT_EQ(failureOf(*refused), "lobbyLocked: The lobby is locked, so nobody joins it.");
    EXPECT_NE(own->getId(), host->getId());
    EXPECT_FALSE(own->isLocked());

    venue.getNetworkOf(third).drop();
    venue.run(20);
    host->setLocked(false);
    venue.run(20);
    venue.getNetworkOf(third).comeBack();
    EXPECT_TRUE(venue.waitUntil([&] { return !stays->isLocked(); }));
    EXPECT_EQ(stays->getState(), Lobby::State::Entered);
    EXPECT_EQ(namesOf(*venue.join(second, host->getInviteCode())).front(), "Ana");
}

// Every member sees one owner at a time: the one that the owner names, or the first connected one in the order they joined.
TEST_F(LobbyConnectionTest, HandsTheLobbyToOneNextOwner) {
    Venue venue({.resumeWindow = 5.0});
    LobbyConnection& first = *venue.connect("Ana", false);
    LobbyConnection& second = *venue.connect("Bruno", false);
    const std::shared_ptr<Lobby> host = venue.host(first, {});
    const std::shared_ptr<Lobby> away = venue.join(second, host->getId());
    const std::shared_ptr<Lobby> next = venue.join(*venue.connect("Caio", false), host->getId());
    const std::shared_ptr<Lobby> last = venue.join(*venue.connect("Duda", false), host->getId());
    venue.run(20);
    static_cast<void>(newsOf(*last));

    host->transferOwnership(next->getLocalMember());
    venue.run(20);
    next->transferOwnership(host->getLocalMember());
    venue.run(20);
    EXPECT_EQ(newsOf(*last), (std::vector<std::string>{"ownerChanged " + next->getLocalMember(), "ownerChanged " + host->getLocalMember()}));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { next->transferOwnership(last->getLocalMember()); }), "failed");

    // A request of the owner that arrives after the lobby changed hands changes nothing and ends nobody.
    host->transferOwnership(next->getLocalMember());
    host->replaceData(modeOf("late", core::Variant::fromInteger(1)));
    host->removeMember(last->getLocalMember());
    venue.run(20);
    EXPECT_EQ(newsOf(*last), std::vector<std::string>{"ownerChanged " + next->getLocalMember()});
    EXPECT_EQ(first.getState(), LobbyConnection::State::Open);

    host->close();
    venue.getNetworkOf(second).drop();
    venue.run(20);
    next->close();
    venue.run(20);
    EXPECT_EQ(newsOf(*last), (std::vector<std::string>{"left " + host->getLocalMember(), "connectionChanged " + away->getLocalMember() + " away", "left " + next->getLocalMember(), "ownerChanged " + last->getLocalMember()}));
}

// The match goes with the lobby: the server of the earlier owner ends before the next one starts, so no player hears two of them.
TEST_F(LobbyConnectionTest, TheServerOfTheMatchMovesWithTheLobby) {
    Venue venue({});
    LobbyConnection& first = *venue.connect("Ana", true);
    LobbyConnection& second = *venue.connect("Bruno", true);
    const std::shared_ptr<Lobby> host = venue.host(first, {});
    const std::shared_ptr<Lobby> next = venue.join(second, host->getId());
    const Peer server = Venue::openPeer(first, *host, Peer::Role::Server);
    std::optional<Peer> client(Venue::openPeer(second, *next, Peer::Role::Client));
    venue.run(50);
    static_cast<void>(heardBy(server));
    static_cast<void>(heardBy(*client));

    host->transferOwnership(next->getLocalMember());
    venue.run(50);
    EXPECT_EQ(heardBy(server), std::vector<std::string>{"left " + next->getLocalMember()});
    EXPECT_EQ(heardBy(*client), std::vector<std::string>{"left " + host->getLocalMember()});

    client.reset();
    const Peer nextServer = Venue::openPeer(second, *next, Peer::Role::Server);
    const Peer nextClient = Venue::openPeer(first, *host, Peer::Role::Client);
    venue.run(50);
    EXPECT_EQ(heardBy(nextClient), std::vector<std::string>{"joined " + next->getLocalMember()});
    nextServer.send(nextClient.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("state"));
    venue.run(20);
    EXPECT_EQ(heardBy(nextClient), std::vector<std::string>{"state"});
}

TEST_F(LobbyConnectionTest, AnOwnerThatHandsTheLobbyOverAsItOpensItsServerStaysConnected) {
    Venue venue({});
    LobbyConnection& first = *venue.connect("Ana", false);
    const std::shared_ptr<Lobby> host = venue.host(first, {});
    const std::shared_ptr<Lobby> next = venue.join(*venue.connect("Bruno", false), host->getId());
    venue.run(20);
    host->transferOwnership(next->getLocalMember());
    std::optional<Peer> server(Venue::openPeer(first, *host, Peer::Role::Server));
    venue.run(20);
    EXPECT_EQ(first.getState(), LobbyConnection::State::Open);
    server.reset();
    const Peer client = Venue::openPeer(first, *host, Peer::Role::Client);
    venue.run(20);
    EXPECT_EQ(client.getLocalPlayer(), 1U);
}

// Two builds of a game that cannot play together never meet by accident, and the sentence tells the person what to update.
TEST_F(LobbyConnectionTest, PlayersOfAnotherVersionOfTheAppDoNotMeet) {
    Venue venue({});
    LobbyConnection& first = *venue.connect("Ana", false);
    LobbyConnection& second = *venue.connect("Bruno", false);
    const std::shared_ptr<Lobby> host = venue.host(first, {.appVersion = "1.1.0"});
    const std::shared_ptr<Lobby> refused = Lobby::join(second.getMatchmaker(), host->getInviteCode(), {.appVersion = "1.0.0"});
    const std::shared_ptr<Lobby> own = venue.enter(Lobby::joinOrHost(second.getMatchmaker(), {}, {.appVersion = "1.0.0"}));
    EXPECT_EQ(failureOf(*refused), "versionMismatch: The players of the lobby have the version \"1.1.0\" of the app, and this player has \"1.0.0\". Update the older app.");
    EXPECT_NE(own->getId(), host->getId());

    std::optional<std::size_t> found;
    second.getMatchmaker().findLobbies({.appVersion = "1.0.0"}, core::ContractCallback::make<MatchmakerClient::Found>([&found](const MatchmakerClient::Found& answer) { found = answer.lobbies.size(); }));
    EXPECT_TRUE(venue.waitUntil([&found] { return found.has_value(); }));
    EXPECT_EQ(found, 1U);
    EXPECT_EQ(venue.enter(Lobby::join(second.getMatchmaker(), host->getInviteCode(), {.appVersion = "1.1.0"}))->getId(), host->getId());
}

// The server decides each request as one step, so a hundred players who ask in the same moment all get a place, whatever the size of the lobbies and whether anybody shares their filter.
TEST_F(LobbyConnectionTest, SeatsAHundredPlayersWhoAskAtOnce) {
    struct Rush {
        std::uint32_t maxMembers;
        bool shared;
        std::size_t lobbies;
    };
    constexpr int kPlayers = 100;
    for (const Rush& rush : {Rush{4, true, 25}, Rush{8, true, 13}, Rush{1, true, 100}, Rush{4, false, 100}}) {
        SCOPED_TRACE(std::format("{} members, shared {}", rush.maxMembers, rush.shared));
        Venue venue({});
        std::vector<std::shared_ptr<Lobby>> places;
        for (int player = 0; player < kPlayers; ++player) {
            const core::Variant filter = modeOf("race", core::Variant::fromInteger(rush.shared ? 0 : player));
            LobbyConnection& connection = *venue.connect("Ana", false, static_cast<std::size_t>(player % 2));
            places.push_back(Lobby::joinOrHost(connection.getMatchmaker(), filter, {.maxMembers = rush.maxMembers, .data = core::Variant::fromMap({{"map", core::Variant::fromString("ice")}})}));
        }

        EXPECT_TRUE(venue.waitUntil([&places] { return std::ranges::all_of(places, [](const std::shared_ptr<Lobby>& place) { return place->getState() == Lobby::State::Entered; }); }));
        venue.run(20);
        std::set<std::string> lobbies;
        for (const std::shared_ptr<Lobby>& place : places) {
            lobbies.insert(place->getId());
            EXPECT_LE(place->getMembers().size(), rush.maxMembers);
            EXPECT_EQ(place->getData().find("map")->getString(), "ice");
        }

        EXPECT_EQ(lobbies.size(), rush.lobbies);
        EXPECT_EQ(venue.getServer().getStats().members, static_cast<std::uint32_t>(kPlayers));
    }
}

// A player that gives up while the server decides, by its own choice or with its connection, leaves no lobby behind that others find empty.
TEST_F(LobbyConnectionTest, LeavesNoEmptyLobbyBehindWhenAPlayerGivesUp) {
    Venue venue({.resumeWindow = 5.0});
    LobbyConnection& first = *venue.connect("Ana", false);
    LobbyConnection& second = *venue.connect("Bruno", false);
    const std::shared_ptr<Lobby> given = Lobby::joinOrHost(first.getMatchmaker(), {}, {});
    const std::shared_ptr<Lobby> dropped = Lobby::joinOrHost(second.getMatchmaker(), {}, {});
    venue.run(2);
    given->close();
    venue.run(3);
    venue.getNetworkOf(second).drop();
    venue.run(20);
    EXPECT_EQ(dropped->getState(), Lobby::State::Failed);

    const std::shared_ptr<Lobby> own = venue.enter(Lobby::joinOrHost(first.getMatchmaker(), {}, {}));
    venue.run(5);
    EXPECT_EQ(namesOf(*own), std::vector<std::string>{"Ana"});
    venue.run(550);
    EXPECT_EQ(venue.getServer().getStats().lobbies, 1U);
}

// A lobby that waits for players who are all away never turns a new one down, and one with a player in it stays.
TEST_F(LobbyConnectionTest, ALobbyWhosePlayersAreAllAwayGivesWay) {
    Venue venue({.maxLobbies = 1, .resumeWindow = 5.0});
    LobbyConnection& first = *venue.connect("Ana", false);
    LobbyConnection& second = *venue.connect("Bruno", false);
    const std::shared_ptr<Lobby> held = venue.host(first, {});
    const std::shared_ptr<Lobby> refused = Lobby::host(second.getMatchmaker(), {});
    venue.run(20);
    EXPECT_EQ(failureOf(*refused), "serverFull: The server holds as many lobbies as it takes.");

    venue.getNetworkOf(first).drop();
    venue.run(20);
    EXPECT_EQ(venue.host(second, {})->getState(), Lobby::State::Entered);
    venue.getNetworkOf(first).comeBack();
    venue.run(20);
    EXPECT_EQ(failureOf(*held), "sessionExpired: The lobby server no longer knows the player, so its lobbies ended.");
}

// A search shows no lobby that a player cannot enter from it.
TEST_F(LobbyConnectionTest, FindsThePublicLobbiesWithRoomThatHoldTheFilter) {
    Venue venue({});
    LobbyConnection& connection = *venue.connect("Ana", false);
    const std::shared_ptr<Lobby> open = venue.host(connection, {.maxMembers = 4, .data = modeOf("race", core::Variant::fromInteger(3))});
    const std::shared_ptr<Lobby> hidden = venue.host(connection, {.maxMembers = 4, .visibility = Lobby::Visibility::Private, .data = open->getData()});
    const std::shared_ptr<Lobby> full = venue.host(connection, {.maxMembers = 1, .data = open->getData()});
    const std::shared_ptr<Lobby> other = venue.host(connection, {.maxMembers = 4, .data = modeOf("tag", core::Variant::fromInteger(3))});

    std::vector<std::string> found;
    bool answered = false;
    // clang-format off
    connection.getMatchmaker().findLobbies({.filter = modeOf("race", core::Variant::fromNumber(3.0))}, core::ContractCallback::make<MatchmakerClient::Found>([&found, &answered](const MatchmakerClient::Found& answer) {
        answered = true;
        for (const HaylenNetMatchmakerLobbyInfo& item : answer.lobbies) {
            const MatchmakerClient::LobbyInfo lobby = MatchmakerClient::LobbyInfo::fromC(item);
            EXPECT_EQ(lobby.memberCount, 1U);
            EXPECT_EQ(lobby.maxMembers, 4U);
            found.emplace_back(lobby.id);
        }
    }));
    // clang-format on

    EXPECT_TRUE(venue.waitUntil([&answered] { return answered; }));
    EXPECT_EQ(found, std::vector<std::string>{open->getId()});
}

// The two ways to a player take different times, and the direct one loses what was on it when it ends, while the game hears one stream.
TEST_F(LobbyConnectionTest, MovesToTheDirectConnectionAndBackWithoutLosingOrReorderingAMessage) {
    Venue venue({});
    LobbyConnection& first = *venue.connect("Ana", true);
    LobbyConnection& second = *venue.connect("Bruno", true);
    const std::shared_ptr<Lobby> host = venue.host(first, {});
    const std::shared_ptr<Lobby> guest = venue.join(second, host->getId());
    const Peer server = Venue::openPeer(first, *host, Peer::Role::Server);
    const Peer client = Venue::openPeer(second, *guest, Peer::Role::Client);

    std::vector<PeerHarness::Received> joined;
    // clang-format off
    EXPECT_TRUE(venue.waitUntil([&] {
        PeerHarness::take(server, joined);
        PeerHarness::take(client, joined);
        return joined.size() == 2;
    }));
    // clang-format on

    constexpr int kMessages = 300;
    constexpr int kCut = 200;
    std::vector<std::string> sent;
    std::vector<std::string> forth;
    std::vector<std::string> back;
    bool direct = false;
    for (int index = 0; index < kMessages; ++index) {
        sent.push_back(std::to_string(index));
        client.send(server.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(sent.back()));
        server.send(client.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(sent.back()));
        if (index == kCut) {
            direct = !client.getStats(server.getLocalPlayer()).relayed;
            venue.getPeerConnections().cut();
        }

        venue.step();
        take(server, Peer::Channel::ReliableOrdered, forth);
        take(client, Peer::Channel::ReliableOrdered, back);
    }

    venue.run(100);
    take(server, Peer::Channel::ReliableOrdered, forth);
    take(client, Peer::Channel::ReliableOrdered, back);
    EXPECT_TRUE(direct);
    EXPECT_EQ(forth, sent);
    EXPECT_EQ(back, sent);
    EXPECT_TRUE(client.getStats(server.getLocalPlayer()).relayed);
    EXPECT_GT(venue.getServer().getStats().relayedBytes, 0U);
}

// Anyone reaches the port of a lobby server, so a client that breaks the protocol leaves and the others play on.
TEST_F(LobbyConnectionTest, DropsAPlayerThatBreaksTheProtocolAndKeepsTheOthers) {
    Venue venue({});
    LobbyConnection& connection = *venue.connect("Ana", false);
    const std::shared_ptr<Lobby> lobby = venue.host(connection, {});
    const std::string_view hello("\x01\x00\x04\x00\x00\x00", 6);
    const std::vector<std::vector<std::string_view>> attempts{
        // No message, a kind that no protocol has and a request before the greeting.
        {std::string_view()},
        {std::string_view("\xFF", 1)},
        {std::string_view("\x0A\x01", 2)},
        // A second greeting, a message that only the server sends, a name that ends past the message and bytes after the end of one.
        {hello, hello},
        {hello, std::string_view("\x12\x01\x00\x00", 4)},
        {std::string_view("\x01\x00\x04\x7F"
                          "a",
                          5)},
        {hello, std::string_view("\x0A\x01\x00", 3)},
    };

    for (std::size_t index = 0; index < attempts.size(); ++index) {
        const Peer client = venue.addClient();
        venue.run(10);
        for (const std::string_view bytes : attempts[index]) {
            client.send(1, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(bytes));
        }

        venue.run(20);
        std::vector<PeerHarness::Received> events;
        PeerHarness::take(client, events);
        ASSERT_FALSE(events.empty());
        EXPECT_EQ(events.back().kind, Peer::EventKind::Left) << index;
    }

    EXPECT_EQ(venue.getServer().getStats().players, 1U);
    EXPECT_EQ(lobby->getState(), Lobby::State::Entered);
}

// Connections that never greet the server leave their places to the players, who stay however long they say nothing.
TEST_F(LobbyConnectionTest, EndsTheConnectionsThatNeverGreet) {
    Venue venue({});
    LobbyConnection& connection = *venue.connect("Ana", false);
    const Peer silent = venue.addClient();
    const Peer refused = venue.addClient();
    venue.run(10);
    refused.send(1, Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(std::string_view("\x01\x00\x7F\x00", 4)));
    venue.run(400);
    EXPECT_EQ(venue.getServer().getStats().players, 3U);

    venue.run(200);
    EXPECT_EQ(venue.getServer().getStats().players, 1U);
    EXPECT_EQ(connection.getState(), LobbyConnection::State::Open);
    for (const Peer* peer : {&silent, &refused}) {
        std::vector<PeerHarness::Received> events;
        PeerHarness::take(*peer, events);
        ASSERT_FALSE(events.empty());
        EXPECT_EQ(events.back().kind, Peer::EventKind::Left);
    }
}

// The connection keeps to the rate of the server by itself, through what waits after a call that is refused too, and nothing is lost.
TEST_F(LobbyConnectionTest, CarriesAllThatItTookAtTheRateOfTheServer) {
    Venue venue({.maxBytesPerSecond = LobbyServer::kMinBytesPerSecond});
    LobbyConnection& first = *venue.connect("Ana", false);
    LobbyConnection& second = *venue.connect("Bruno", false);
    const std::shared_ptr<Lobby> host = venue.host(first, {});
    const std::shared_ptr<Lobby> guest = venue.join(second, host->getId());
    const Peer server = Venue::openPeer(first, *host, Peer::Role::Server);
    const Peer client = Venue::openPeer(second, *guest, Peer::Role::Client);
    venue.run(20);

    std::vector<std::string> sent;
    std::string refusal;
    while (refusal.empty() && sent.size() < 100) {
        const std::string message = std::to_string(sent.size()) + std::string(200000, 'x');
        refusal = test::ContractFailure::codeOf([&] { client.send(server.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(message)); });
        if (refusal.empty()) {
            sent.push_back(message);
        }
    }

    EXPECT_EQ(refusal, "busy");
    std::vector<std::string> received;
    // clang-format off
    EXPECT_TRUE(venue.waitUntil([&] {
        take(server, Peer::Channel::ReliableOrdered, received);
        return received.size() == sent.size();
    }));
    // clang-format on
    EXPECT_TRUE(received == sent);
    EXPECT_EQ(guest->getState(), Lobby::State::Entered);
}

// A direct connection carries more than the server does, so what it loses at its end goes through the server at the rate of the server.
TEST_F(LobbyConnectionTest, RecoversMoreThanTheServerCarriesInASecondFromALostDirectConnection) {
    Venue venue({.maxBytesPerSecond = LobbyServer::kMinBytesPerSecond});
    LobbyConnection& first = *venue.connect("Ana", true);
    LobbyConnection& second = *venue.connect("Bruno", true);
    const std::shared_ptr<Lobby> host = venue.host(first, {});
    const std::shared_ptr<Lobby> guest = venue.join(second, host->getId());
    const Peer server = Venue::openPeer(first, *host, Peer::Role::Server);
    const Peer client = Venue::openPeer(second, *guest, Peer::Role::Client);
    venue.run(100);
    ASSERT_FALSE(client.getStats(server.getLocalPlayer()).relayed);

    std::vector<std::string> sent;
    for (int index = 0; index < 10; ++index) {
        sent.push_back(std::to_string(index) + std::string(200000, 'x'));
        client.send(server.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf(sent.back()));
    }

    venue.getPeerConnections().cut();
    std::vector<std::string> received;
    // clang-format off
    EXPECT_TRUE(venue.waitUntil([&] {
        take(server, Peer::Channel::ReliableOrdered, received);
        return received.size() == sent.size();
    }));
    // clang-format on
    EXPECT_TRUE(received == sent);
    EXPECT_EQ(guest->getState(), Lobby::State::Entered);
}

TEST_F(LobbyConnectionTest, EndsThePlaceOfAPlayerThatSendsMoreThanTheServerCarries) {
    Venue venue({.maxRequestsPerSecond = 10000.0, .maxBytesPerSecond = LobbyServer::kMinBytesPerSecond});
    LobbyConnection& connection = *venue.connect("Ana", false);
    const std::shared_ptr<Lobby> host = venue.host(connection, {});
    const std::shared_ptr<Lobby> guest = venue.join(*venue.connect("Bruno", false), host->getId());

    flood(*host);
    EXPECT_TRUE(venue.waitUntil([&host] { return host->getState() == Lobby::State::Closed; }));
    EXPECT_EQ(failureOf(*host), "failed: The player sent more bytes than the lobby server carries for one player, so it is in the lobby no more.");
    EXPECT_TRUE(venue.waitUntil([&guest] { return guest->getMembers().size() == 1; }));
    EXPECT_EQ(connection.getState(), LobbyConnection::State::Open);
}

// A message that one peer carries and another one refuses, or an answer that no message of a peer holds, would end a player that did nothing wrong.
TEST_F(LobbyConnectionTest, RefusesAPeerThatCannotCarryWhatTheServerSends) {
    const std::shared_ptr<LobbyServer> server = LobbyServer::create({});
    const auto add = [&server](std::uint64_t size) { server->addPeer(LocalNetwork::create({.maxReliableSize = size})->addPeer(Peer::Role::Server)); };
    EXPECT_THROW(add(100000), std::invalid_argument);
    EXPECT_NO_THROW(add(200000));
    EXPECT_NO_THROW(add(200000));
    EXPECT_THROW(add(262144), std::invalid_argument);
}

// Whoever finds the lobby of others by trying codes needs many tries, which neither one connection nor many from one address get.
TEST_F(LobbyConnectionTest, RefusesTheJoinsOfAPlayerAndOfAnAddressThatGuessCodesUntilTimePasses) {
    struct Case {
        std::string address;
        std::size_t players = 1;
    };

    const std::string wrongCode = "WRONG1";
    for (const Case& guessing : {Case{.address = {}, .players = 1}, Case{.address = "203.0.113.7", .players = 3}}) {
        SCOPED_TRACE(guessing.players);
        Venue venue({.maxFailedJoinsPerMinute = 3.0, .maxAddressFailedJoinsPerMinute = 3.0}, {.address = guessing.address});
        const std::shared_ptr<Lobby> hidden = venue.host(*venue.connect("Ana", false, 1), {.visibility = Lobby::Visibility::Private});
        std::vector<std::shared_ptr<LobbyConnection>> players;
        for (std::size_t index = 0; index < 3; ++index) {
            if (index < guessing.players) {
                players.push_back(venue.connect("Bruno", false));
            }

            const std::shared_ptr<Lobby> guess = Lobby::join(players.back()->getMatchmaker(), wrongCode, {});
            EXPECT_TRUE(venue.waitUntil([&guess] { return guess->getState() == Lobby::State::Failed; }));
            EXPECT_EQ(failureOf(*guess), "notFound: No lobby has this ID or invite code.");
        }

        LobbyConnection& last = guessing.address.empty() ? *players.back() : *venue.connect("Caio", false);
        const std::shared_ptr<Lobby> refused = Lobby::join(last.getMatchmaker(), hidden->getInviteCode(), {});
        EXPECT_TRUE(venue.waitUntil([&refused] { return refused->getState() == Lobby::State::Failed; }));
        EXPECT_EQ(failureOf(*refused), "busy: Too many joins named no lobby. Wait a moment, check the invite code and join again.");

        // Three joins in a minute leave room for one more after 20 seconds.
        venue.run(2100);
        EXPECT_EQ(venue.join(last, hidden->getInviteCode())->getId(), hidden->getId());
    }
}

// The owner of a match hears later than the others that the server took its place, and its direct connections still work until then.
TEST_F(LobbyConnectionTest, NobodyHearsAnOwnerAfterTheServerNamedTheNextOne) {
    Venue venue({.maxRequestsPerSecond = 10000.0, .maxBytesPerSecond = LobbyServer::kMinBytesPerSecond}, {.secondLatency = 0.3});
    LobbyConnection& far = *venue.connect("Ana", true, 1);
    LobbyConnection& near = *venue.connect("Bruno", true);
    LobbyConnection& relayed = *venue.connect("Caio", false);
    const std::shared_ptr<Lobby> owner = venue.host(far, {});
    const std::shared_ptr<Lobby> next = venue.join(near, owner->getId());
    const std::shared_ptr<Lobby> other = venue.join(relayed, owner->getId());
    const Peer server = Venue::openPeer(far, *owner, Peer::Role::Server);
    const Peer client = Venue::openPeer(near, *next, Peer::Role::Client);
    venue.run(200);
    ASSERT_FALSE(server.getStats(client.getLocalPlayer()).relayed);

    flood(*owner);

    std::vector<PeerHarness::Received> events;
    int sentAfter = 0;
    while (owner->getState() == Lobby::State::Entered && sentAfter < Venue::kMaxSteps) {
        server.send(client.getLocalPlayer(), Peer::Channel::Unreliable, PeerHarness::bytesOf("state"));
        sentAfter += next->getOwner() == next->getLocalMember() ? 1 : 0;
        venue.step();
        PeerHarness::take(client, events);
    }

    EXPECT_EQ(owner->getState(), Lobby::State::Closed);
    EXPECT_GT(sentAfter, 0);
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(events.back().kind, Peer::EventKind::Left);
}

// A server that takes the connection and never answers keeps the peer silent, so the connection keeps the time itself.
TEST_F(LobbyConnectionTest, ClosesWhenNoServerAnswersInTime) {
    const std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    const Peer silent = network->addPeer(Peer::Role::Server);
    const std::shared_ptr<LobbyConnection> connection = LobbyConnection::create(network->addPeer(Peer::Role::Client), {.playerName = "Ana", .connectTimeout = 2.0});
    const std::shared_ptr<Lobby> lobby = Lobby::join(connection->getMatchmaker(), "K7QX4M", {});
    static_cast<void>(connection->update(100.0));
    static_cast<void>(connection->update(101.9));
    EXPECT_EQ(connection->getState(), LobbyConnection::State::Connecting);

    static_cast<void>(connection->update(102.0));
    EXPECT_EQ(connection->getState(), LobbyConnection::State::Closed);
    EXPECT_EQ(lobby->getState(), Lobby::State::Failed);
    EXPECT_EQ(failureOf(*lobby), "timeout: The lobby server did not answer.");
}

// The time of the connection stands still, so only the refusal of the socket closes it.
TEST_F(LobbyConnectionTest, ClosesAsSoonAsItsTransportFails) {
    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    const auto socket = std::make_shared<WebSocket>(jobs, "ws://127.0.0.1:" + std::to_string(test::LoopbackServer::findRefusedPort()));
    const std::shared_ptr<LobbyConnection> connection = LobbyConnection::create(socket->addPeer(), {.playerName = "Ana"});
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (connection->getState() != LobbyConnection::State::Closed && std::chrono::steady_clock::now() < deadline) {
        static_cast<void>(jobs.poll(std::chrono::milliseconds(5)));
        static_cast<void>(socket->pump());
        static_cast<void>(connection->update(100.0));
    }

    EXPECT_EQ(connection->getState(), LobbyConnection::State::Closed);
    EXPECT_EQ(failureOf(*connection), "failed: The lobby server did not answer.");
}

TEST_F(LobbyConnectionTest, TellsAClientOfALobbyThatItsServerNeverCame) {
    Venue venue({});
    LobbyConnection& first = *venue.connect("Ana", false);
    LobbyConnection& second = *venue.connect("Bruno", false);
    const std::shared_ptr<Lobby> host = venue.host(first, {});
    const std::shared_ptr<Lobby> guest = venue.join(second, host->getId());
    const Peer client = Venue::openPeer(second, *guest, Peer::Role::Client);
    venue.run(20);

    guest->close();
    std::vector<PeerHarness::Received> events;
    PeerHarness::take(client, events);
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events[0].kind, Peer::EventKind::Left);
    EXPECT_EQ(events[0].player, 0U);
}

// Two players drop at the same moment, as when the server goes away, and the match between them never hears of it.
TEST_F(LobbyConnectionTest, ADirectMatchGoesOnWhileTheServerIsAwayAndAfterItCameBack) {
    Venue venue({});
    const Match match = startMatch(venue, true);
    std::vector<std::string> sent;
    exchange(venue, match, 50, sent);
    venue.getNetworkOf(match.first).drop();
    venue.getNetworkOf(match.second).drop();
    exchange(venue, match, 500, sent);
    EXPECT_EQ(match.first.getState(), LobbyConnection::State::Reconnecting);
    EXPECT_EQ(match.host->getState(), Lobby::State::Entered);
    EXPECT_EQ(venue.getServer().getStats().players, 0U);

    // The data that the owner sets meanwhile reaches the server once it is back.
    const core::Variant data = modeOf("race", core::Variant::fromInteger(3));
    match.host->replaceData(data);
    venue.getNetworkOf(match.first).comeBack();
    exchange(venue, match, 100, sent);
    EXPECT_EQ(match.first.getState(), LobbyConnection::State::Open);
    venue.getNetworkOf(match.second).comeBack();
    exchange(venue, match, 100, sent);
    EXPECT_EQ(match.second.getState(), LobbyConnection::State::Open);
    EXPECT_EQ(match.guest->getData(), data);
    EXPECT_EQ(match.guest->getOwner(), match.host->getLocalMember());

    // The way through the server works again, which takes the match over as the direct connection ends.
    EXPECT_FALSE(match.hostPeer.getStats(match.guestPeer.getLocalPlayer()).relayed);
    venue.getPeerConnections().cut();
    exchange(venue, match, 100, sent);
    venue.run(100);
    EXPECT_TRUE(match.hostPeer.getStats(match.guestPeer.getLocalPlayer()).relayed);
    for (const Peer* peer : {&match.hostPeer, &match.guestPeer}) {
        std::vector<std::string> ordered;
        std::vector<std::string> unordered;
        collect(*peer, ordered, unordered);
        EXPECT_EQ(ordered, sent);
        std::ranges::sort(unordered, {}, [](const std::string& text) { return std::stoi(text); });
        EXPECT_EQ(unordered, sent);
    }
}

// The match outlives the lobby when nobody brings the server back, until one of the players leaves it.
TEST_F(LobbyConnectionTest, ADirectMatchOutlivesAServerThatStaysAway) {
    Venue venue({.resumeWindow = 5.0});
    const Match match = startMatch(venue, true);
    std::string failure;
    venue.getServer().close();
    venue.getNetworkOf(match.first).drop();
    venue.getNetworkOf(match.second).drop();
    match.first.getMatchmaker().findLobbies({}, core::ContractCallback::make<MatchmakerClient::Found>([&failure](const MatchmakerClient::Found& answer) { failure = answer.message; }));
    std::vector<std::string> sent;
    exchange(venue, match, 400, sent);
    EXPECT_EQ(failure, "The connection to the lobby server ended.");
    EXPECT_EQ(match.host->getState(), Lobby::State::Entered);

    exchange(venue, match, 200, sent);
    EXPECT_EQ(match.first.getState(), LobbyConnection::State::Closed);
    EXPECT_EQ(failureOf(match.first), "failed: The connection to the lobby server ended.");
    EXPECT_EQ(match.host->getState(), Lobby::State::Closed);
    venue.run(10);
    std::vector<std::string> ordered;
    std::vector<std::string> unordered;
    collect(match.guestPeer, ordered, unordered);
    EXPECT_EQ(ordered, sent);
    EXPECT_FALSE(match.first.isOver());

    match.guestPeer.disconnect(match.hostPeer.getLocalPlayer());
    venue.run(10);
    EXPECT_EQ(heardBy(match.hostPeer).back(), "left " + match.guest->getLocalMember());
}

// Whoever waits in a lobby sees who is away, and a player that the server alone reaches leaves the match and joins it again.
TEST_F(LobbyConnectionTest, ShowsWhoIsAwayAndJoinsARelayedPlayerAgain) {
    Venue venue({});
    const Match match = startMatch(venue, false);
    const std::string host = match.host->getLocalMember();
    const std::string guest = match.guest->getLocalMember();
    match.guestPeer.send(match.hostPeer.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("before"));
    venue.run(10);
    venue.getNetworkOf(match.second).drop();
    venue.run(100);
    EXPECT_EQ(newsOf(*match.host), std::vector<std::string>{"connectionChanged " + guest + " away"});
    EXPECT_FALSE(match.host->getMembers()[1].connected);
    EXPECT_EQ(heardBy(match.hostPeer), (std::vector<std::string>{"before", "left " + guest}));
    EXPECT_EQ(heardBy(match.guestPeer), std::vector<std::string>{"left " + host});

    // Somebody who enters meanwhile sees it too, and the one who is away hears of the new member as it comes back.
    LobbyConnection& third = *venue.connect("Caio", false);
    const std::shared_ptr<Lobby> late = venue.join(third, match.host->getId());
    venue.run(10);
    ASSERT_EQ(late->getMembers().size(), 3U);
    EXPECT_FALSE(late->getMembers()[1].connected);

    venue.getNetworkOf(match.second).comeBack();
    venue.run(50);
    EXPECT_EQ(newsOf(*match.host), (std::vector<std::string>{"joined " + late->getLocalMember(), "connectionChanged " + guest + " connected"}));
    EXPECT_EQ(newsOf(*match.guest), std::vector<std::string>{"joined " + late->getLocalMember()});
    EXPECT_TRUE(late->getMembers()[1].connected);
    EXPECT_EQ(heardBy(match.hostPeer), std::vector<std::string>{"joined " + guest});
    EXPECT_EQ(heardBy(match.guestPeer), std::vector<std::string>{"joined " + host});

    std::vector<std::string> sent;
    exchange(venue, match, 100, sent);
    venue.run(20);
    for (const Peer* peer : {&match.hostPeer, &match.guestPeer}) {
        std::vector<std::string> ordered;
        std::vector<std::string> unordered;
        collect(*peer, ordered, unordered);
        EXPECT_EQ(ordered, sent);
        EXPECT_EQ(unordered.size(), sent.size());
    }
}

// A game keeps the character of a player that may return, so both sides hear whether a leave is for good and whether a join is a return.
TEST_F(LobbyConnectionTest, TellsAPlayerThatMayReturnFromOneThatIsGone) {
    Venue venue({.resumeWindow = 5.0});
    const Match match = startMatch(venue, false);
    venue.getNetworkOf(match.second).drop();
    venue.run(50);
    venue.getNetworkOf(match.second).comeBack();
    venue.run(50);
    EXPECT_EQ(PeerHarness::fatesAt(match.hostPeer), (std::vector<std::string>{"mayReturn", "returned"}));
    EXPECT_EQ(PeerHarness::fatesAt(match.guestPeer), (std::vector<std::string>{"mayReturn", "returned"}));

    // A player whose window ran out is gone for both sides, and one that enters the lobby again takes a new place.
    venue.getNetworkOf(match.second).drop();
    venue.run(600);
    EXPECT_EQ(PeerHarness::fatesAt(match.hostPeer), (std::vector<std::string>{"mayReturn", "left"}));
    EXPECT_EQ(PeerHarness::fatesAt(match.guestPeer), (std::vector<std::string>{"mayReturn", "left"}));
    LobbyConnection& again = *venue.connect("Caio", false);
    const std::shared_ptr<Lobby> late = venue.join(again, match.host->getId());
    const Peer latePeer = Venue::openPeer(again, *late, Peer::Role::Member);
    venue.run(50);
    EXPECT_EQ(PeerHarness::fatesAt(match.hostPeer), std::vector<std::string>{"joined"});
    late->close();
    venue.run(50);
    EXPECT_EQ(PeerHarness::fatesAt(match.hostPeer), std::vector<std::string>{"left"});
}

// A server that started again knows nobody, so a player that waits for it hears at once that its lobby and its match are over.
TEST_F(LobbyConnectionTest, EndsTheWaitOfAPlayerThatTheServerNoLongerTakesBack) {
    Venue venue({});
    const Match match = startMatch(venue, false);
    venue.getNetworkOf(match.second).drop(true);
    venue.run(50);
    EXPECT_EQ(match.second.getState(), LobbyConnection::State::Reconnecting);
    EXPECT_EQ(PeerHarness::fatesAt(match.guestPeer), std::vector<std::string>{"mayReturn"});

    venue.getNetworkOf(match.second).giveUp();
    venue.run(2);
    EXPECT_EQ(match.second.getState(), LobbyConnection::State::Closed);
    EXPECT_EQ(match.guest->getState(), Lobby::State::Closed);
    EXPECT_EQ(PeerHarness::fatesAt(match.guestPeer), std::vector<std::string>{"left"});
}

// The direct connection ends while the server is away, which one side may notice before the other, so the two start again together.
TEST_F(LobbyConnectionTest, StartsAgainWithAPlayerWhoseDirectConnectionEndedMeanwhile) {
    Venue venue({});
    const Match match = startMatch(venue, true);
    const std::string host = match.host->getLocalMember();
    const std::string guest = match.guest->getLocalMember();
    venue.getNetworkOf(match.second).drop();
    venue.run(20);
    match.hostPeer.send(match.guestPeer.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("lost"));
    venue.getPeerConnections().cut();
    venue.run(20);
    EXPECT_EQ(heardBy(match.hostPeer), std::vector<std::string>{"left " + guest});
    EXPECT_EQ(heardBy(match.guestPeer), std::vector<std::string>{"left " + host});

    venue.getNetworkOf(match.second).comeBack();
    venue.run(100);
    EXPECT_EQ(heardBy(match.hostPeer), std::vector<std::string>{"joined " + guest});
    EXPECT_EQ(heardBy(match.guestPeer), std::vector<std::string>{"joined " + host});
    match.hostPeer.send(match.guestPeer.getLocalPlayer(), Peer::Channel::ReliableOrdered, PeerHarness::bytesOf("new"));
    venue.run(20);
    EXPECT_EQ(heardBy(match.guestPeer), std::vector<std::string>{"new"});
}

// The owner keeps its lobby while it is away. After the window the server names the next one, and nobody hears the old one any more.
TEST_F(LobbyConnectionTest, AnOwnerKeepsItsLobbyForTheWindowAlone) {
    Venue venue({.resumeWindow = 5.0});
    const Match match = startMatch(venue, true);
    const std::string host = match.host->getLocalMember();
    const std::string guest = match.guest->getLocalMember();
    venue.getNetworkOf(match.first).drop();
    venue.run(450);
    EXPECT_EQ(match.guest->getOwner(), host);
    venue.getNetworkOf(match.first).comeBack();
    venue.run(200);
    EXPECT_EQ(match.guest->getOwner(), host);
    EXPECT_EQ(match.host->getState(), Lobby::State::Entered);
    EXPECT_EQ(newsOf(*match.guest), (std::vector<std::string>{"connectionChanged " + host + " away", "connectionChanged " + host + " connected"}));
    EXPECT_TRUE(heardBy(match.guestPeer).empty());

    venue.getNetworkOf(match.first).drop();
    venue.run(550);
    EXPECT_EQ(newsOf(*match.guest), (std::vector<std::string>{"connectionChanged " + host + " away", "left " + host, "ownerChanged " + guest}));
    EXPECT_EQ(heardBy(match.guestPeer), std::vector<std::string>{"left " + host});
    EXPECT_EQ(heardBy(match.hostPeer), std::vector<std::string>{"left " + guest});
    EXPECT_EQ(match.host->getState(), Lobby::State::Closed);
    EXPECT_EQ(venue.getServer().getStats().members, 1U);
}

// The secret of a greeting brings its player back over one connection at a time, for as long as the server keeps its places.
TEST_F(LobbyConnectionTest, OnlyTheSecretOfAPlayerTakesItsPlacesInTheWindow) {
    Venue venue({.resumeWindow = 2.0});
    std::optional<Peer> first(venue.addClient());
    std::optional<Peer> second(venue.addClient());
    const Peer guessing = venue.addClient();
    const Peer late = venue.addClient();
    venue.run(10);
    say(*first, {.kind = LobbyProtocol::Kind::Hello, .count = LobbyProtocol::kVersion, .text = "Ana"});
    say(*first, {.kind = LobbyProtocol::Kind::Host, .place = 1, .count = 2, .data = core::Variant::fromMap({})});
    venue.run(20);
    const LobbyProtocol::Message greeting = greetingOf(*first);
    EXPECT_FALSE(greeting.again);
    EXPECT_EQ(greeting.window, 2000U);
    EXPECT_EQ(greeting.secret.size(), 32U);

    say(guessing, {.kind = LobbyProtocol::Kind::Hello, .member = greeting.member, .count = LobbyProtocol::kVersion, .secret = std::string(32, '0')});
    venue.run(20);
    const LobbyProtocol::Message stranger = greetingOf(guessing);
    EXPECT_FALSE(stranger.again);
    EXPECT_NE(stranger.member, greeting.member);

    // A second connection with the secret ends the first one.
    const LobbyProtocol::Message back{.kind = LobbyProtocol::Kind::Hello, .member = greeting.member, .count = LobbyProtocol::kVersion, .secret = greeting.secret};
    say(*second, back);
    venue.run(20);
    EXPECT_TRUE(greetingOf(*second).again);
    EXPECT_EQ(heardBy(*first).back(), "left 1");
    EXPECT_EQ(venue.getServer().getStats().lobbies, 1U);

    second.reset();
    venue.run(250);
    EXPECT_EQ(venue.getServer().getStats().lobbies, 0U);
    say(late, back);
    venue.run(20);
    EXPECT_FALSE(greetingOf(late).again);
}

// Whoever holds a lobby, a peer or a search of a connection hears that it ended, at once where the server keeps no player for later.
TEST_F(LobbyConnectionTest, EndsEverythingOfTheConnectionWhenTheServerCloses) {
    Venue venue({.resumeWindow = 0.0});
    LobbyConnection& first = *venue.connect("Ana", false);
    LobbyConnection& second = *venue.connect("Bruno", false);
    const std::shared_ptr<Lobby> host = venue.host(first, {});
    const std::shared_ptr<Lobby> guest = venue.join(second, host->getId());
    const Peer server = Venue::openPeer(first, *host, Peer::Role::Server);
    const Peer client = Venue::openPeer(second, *guest, Peer::Role::Client);
    venue.run(20);

    std::string failure;
    venue.getServer().close();
    first.getMatchmaker().findLobbies({}, core::ContractCallback::make<MatchmakerClient::Found>([&failure](const MatchmakerClient::Found& answer) { failure = answer.message; }));
    EXPECT_TRUE(venue.waitUntil([&first] { return first.getState() == LobbyConnection::State::Closed; }));
    EXPECT_EQ(failureOf(first), "failed: The connection to the lobby server ended.");
    EXPECT_EQ("failed: " + failure, failureOf(first));
    EXPECT_EQ(host->getState(), Lobby::State::Closed);
    EXPECT_EQ(failureOf(*host), failureOf(first));

    std::vector<PeerHarness::Received> events;
    PeerHarness::take(server, events);
    ASSERT_EQ(events.size(), 2U);
    EXPECT_EQ(events.back().kind, Peer::EventKind::Left);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(Lobby::join(first.getMatchmaker(), "NOCODE", {})); }), "failed");
}

} // namespace haylen::net
