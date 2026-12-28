#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/SignalledSession.hpp"
#include "net/DirectExchange.hpp"
#include "net/NatSimulator.hpp"
#include "net/NetworkEndpoint.hpp"
#include "support/ContractFailure.hpp"

namespace haylen::net {

// The players are machines of the simulated internet, and the test carries their signals as the server of a lobby does, one step later. The time is the one that the steps count, so nothing waits for a clock.
class DirectExchangeTest : public ::testing::Test {
  protected:
    using Kind = NatSimulator::Kind;
    using Lines = std::vector<std::string>;

    struct Player {
        std::size_t host = 0;
        bool localAddresses = false;
        bool serves = false;
        std::unique_ptr<DirectExchange> exchange;
        Lines events;
    };

    struct Signal {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        std::string text;
    };

    // The steps of a wait, which last longer than the search for a path.
    static constexpr int kMaxSteps = 400;
    static constexpr double kStepTime = 0.02;

    // Adds a player at the machine and returns its ID.
    std::uint32_t addPlayer(std::size_t host, bool localAddresses = false) {
        players.push_back({.host = host, .localAddresses = localAddresses, .serves = false, .exchange = nullptr, .events = {}});
        const auto id = static_cast<std::uint32_t>(players.size());
        start(id);
        return id;
    }

    // Starts the player with nothing of an earlier start, as an app that opened again.
    void start(std::uint32_t id) {
        Player& player = get(id);
        player.exchange = std::make_unique<DirectExchange>(DirectExchange::Options{.maxMessageSize = 1024, .timeout = 5.0, .signalTimeout = 15.0, .maxPacketsPerSecond = 2000.0, .localAddresses = player.localAddresses});
        player.exchange->setPlayer(id, player.serves);
        player.exchange->setServers({network.getServer(player.host)});
        player.exchange->setLocalEndpoints({network.getInner(player.host)});
    }

    [[nodiscard]] Player& get(std::uint32_t id) {
        return players.at(id - 1);
    }

    void step() {
        time += kStepTime;
        for (const NatSimulator::Arrival& arrival : network.takeArrivals()) {
            for (Player& player : players) {
                if (player.host == arrival.host) {
                    player.exchange->hear(arrival.from, arrival.bytes, time);
                }
            }
        }

        for (const Signal& signal : std::exchange(signals, {})) {
            get(signal.to).exchange->signal(signal.from, signal.text);
        }

        for (std::uint32_t id = 1; id <= players.size(); ++id) {
            Player& player = get(id);
            player.exchange->update(time, [this, &player](const NetworkEndpoint& to, std::span<const std::byte> packet) { network.send(player.host, to, packet); });
            read(id);
        }
    }

    void read(std::uint32_t id) {
        Player& player = get(id);
        player.exchange->readEvents({.write = &DirectExchangeTest::write, .user = &player.events});
        // clang-format off
        player.exchange->readNotices([this, id, &player](const SignalledSession::Event& event) {
            if (event.kind == SignalledSession::EventKind::Signal) {
                signals.push_back({.from = id, .to = event.player, .text = std::string(event.text)});
                return;
            }

            player.events.push_back("failed " + std::to_string(event.player) + " " + std::string(core::EnumNames<Failure::Code>::name(event.code)));
        });
        // clang-format on
    }

    static void write(void* user, const void* item) {
        const Peer::Event event = Peer::Event::fromC(*static_cast<const HaylenNetPeerEvent*>(item));
        std::string line = std::string(core::EnumNames<Peer::EventKind>::name(event.kind)) + " " + std::to_string(event.player);
        if (!event.data.empty()) {
            line += " " + std::string(reinterpret_cast<const char*>(event.data.data()), event.data.size());
        }

        static_cast<Lines*>(user)->push_back(std::move(line));
    }

    // Steps until the player heard the count of events, and answers them all.
    [[nodiscard]] Lines waitFor(std::uint32_t id, std::size_t count) {
        for (int index = 0; index < kMaxSteps && get(id).events.size() < count; ++index) {
            step();
        }

        return std::exchange(get(id).events, {});
    }

    void send(std::uint32_t from, std::uint32_t to, std::string_view text) {
        get(from).exchange->send(to, Peer::Channel::ReliableOrdered, std::as_bytes(std::span(text)));
    }

    // Lets both players join each other and answer a message.
    void expectPlay(std::uint32_t first, std::uint32_t second) {
        ASSERT_EQ(waitFor(first, 1), Lines{"joined " + std::to_string(second)});
        ASSERT_EQ(waitFor(second, 1), Lines{"joined " + std::to_string(first)});
        expectMessages(first, second);
    }

    void expectMessages(std::uint32_t first, std::uint32_t second) {
        send(first, second, "ping");
        EXPECT_EQ(waitFor(second, 1), Lines{"received " + std::to_string(first) + " ping"});
        send(second, first, "pong");
        EXPECT_EQ(waitFor(first, 1), Lines{"received " + std::to_string(second) + " pong"});
    }

    NatSimulator network;
    std::vector<Player> players;
    std::vector<Signal> signals;
    double time = 100.0;
};

// Only a router that picks another port for each address, together with one that lets in only the port that it knows, keeps two players apart, and then both hear at once that a server has to carry their messages.
TEST_F(DirectExchangeTest, OpensAWayThroughEveryPairOfRoutersThatHasOne) {
    struct Pair {
        Kind first;
        Kind second;
        bool opens;
    };
    const std::vector<Pair> pairs{
        {Kind::Open, Kind::Open, true}, {Kind::Open, Kind::FullCone, true}, {Kind::Open, Kind::AddressRestricted, true}, {Kind::Open, Kind::PortRestricted, true}, {Kind::Open, Kind::Symmetric, true}, {Kind::FullCone, Kind::FullCone, true}, {Kind::FullCone, Kind::AddressRestricted, true}, {Kind::FullCone, Kind::PortRestricted, true}, {Kind::FullCone, Kind::Symmetric, true}, {Kind::AddressRestricted, Kind::AddressRestricted, true}, {Kind::AddressRestricted, Kind::PortRestricted, true}, {Kind::AddressRestricted, Kind::Symmetric, true}, {Kind::PortRestricted, Kind::PortRestricted, true}, {Kind::PortRestricted, Kind::Symmetric, false}, {Kind::Symmetric, Kind::Symmetric, false}, {Kind::Firewall, Kind::Firewall, true},
    };

    for (std::size_t index = 0; index < pairs.size() * 2; ++index) {
        const Pair& pair = pairs[index / 2];
        const bool swapped = index % 2 == 1;
        SCOPED_TRACE("Pair " + std::to_string(index / 2) + (swapped ? " swapped" : ""));
        const std::uint32_t first = addPlayer(network.addHost(swapped ? pair.second : pair.first));
        const std::uint32_t second = addPlayer(network.addHost(swapped ? pair.first : pair.second));
        get(first).exchange->connect(second);
        if (pair.opens) {
            expectPlay(first, second);
        } else {
            EXPECT_EQ(waitFor(first, 1), Lines{"failed " + std::to_string(second) + " failed"});
            EXPECT_EQ(waitFor(second, 1), Lines{"failed " + std::to_string(first) + " failed"});
        }
    }
}

// Both players start the connection at the same moment, as two that join a lobby together, and then the app of one of them opens again while the other one still plays with its earlier start.
TEST_F(DirectExchangeTest, ConnectsAgainToAPlayerWhoseAppOpenedAgain) {
    const std::uint32_t first = addPlayer(network.addHost(Kind::PortRestricted));
    const std::uint32_t second = addPlayer(network.addHost(Kind::PortRestricted));
    get(first).exchange->connect(second);
    get(second).exchange->connect(first);
    expectPlay(first, second);

    start(second);
    get(second).exchange->connect(first);
    EXPECT_EQ(waitFor(first, 2), (Lines{"left 2", "joined 2"}));
    EXPECT_EQ(waitFor(second, 1), Lines{"joined 1"});
    expectMessages(first, second);
}

TEST_F(DirectExchangeTest, FollowsAPlayerThatMovesToAnotherNetwork) {
    const std::uint32_t moving = addPlayer(network.addHost(Kind::PortRestricted));
    const std::uint32_t staying = addPlayer(network.addHost(Kind::Open));
    get(moving).exchange->connect(staying);
    expectPlay(moving, staying);

    network.move(get(moving).host);
    expectMessages(moving, staying);
}

// The router gives a new socket another address, and the earlier one is still young when the next player connects.
TEST_F(DirectExchangeTest, TellsTheNextPlayerTheAddressOfANewSocket) {
    const std::uint32_t player = addPlayer(network.addHost(Kind::PortRestricted));
    const std::uint32_t earlier = addPlayer(network.addHost(Kind::Open));
    const std::uint32_t next = addPlayer(network.addHost(Kind::PortRestricted));
    get(player).exchange->connect(earlier);
    expectPlay(player, earlier);

    network.move(get(player).host);
    get(player).exchange->forgetAddresses();
    get(player).exchange->connect(next);
    expectPlay(player, next);
}

// A player that serves sends a whole level to somebody who joins, more messages than a connection has room for, and each one waits for its turn and arrives in its order. A player that serves nobody hears that its connection is full.
TEST_F(DirectExchangeTest, KeepsTheBurstOfAPlayerThatServesForTheOneThatJoins) {
    constexpr std::size_t kBurst = 3000;
    const std::uint32_t server = addPlayer(network.addHost(Kind::Open));
    const std::uint32_t guest = addPlayer(network.addHost(Kind::Open));
    get(server).serves = true;
    start(server);
    get(guest).exchange->connect(server);
    expectPlay(server, guest);

    Lines expected;
    for (std::size_t index = 0; index < kBurst; ++index) {
        send(server, guest, std::to_string(index));
        expected.push_back("received " + std::to_string(server) + " " + std::to_string(index));
    }

    EXPECT_EQ(waitFor(guest, kBurst), expected);

    // clang-format off
    const auto flood = [&] {
        for (std::size_t index = 0; index < kBurst; ++index) {
            send(guest, server, "Too much");
        }
    };
    // clang-format on
    EXPECT_EQ(test::ContractFailure::codeOf(flood), "busy");
}

// Two players of one house meet at the addresses of their network only when both share them, and a player that does not share them sends nothing to a private address that somebody else names, which would reach a stranger in its own network.
TEST_F(DirectExchangeTest, MeetsInsideAHouseOnlyWithTheAddressesOfItsNetwork) {
    const std::size_t host = network.addHost(Kind::PortRestricted);
    const std::size_t neighbor = network.addNeighbor(host);
    const std::uint32_t first = addPlayer(host);
    const std::uint32_t second = addPlayer(neighbor);
    get(first).exchange->connect(second);
    EXPECT_EQ(waitFor(first, 1), Lines{"failed 2 failed"});
    EXPECT_EQ(waitFor(second, 1), Lines{"failed 1 failed"});

    get(first).localAddresses = true;
    get(second).localAddresses = true;
    start(first);
    start(second);
    get(first).exchange->connect(second);
    expectPlay(first, second);

    const std::uint32_t stranger = addPlayer(network.addHost(Kind::PortRestricted));
    get(stranger).exchange->connect(first);
    expectPlay(stranger, first);
    EXPECT_EQ(network.getStrayCount(), 0U);
}

TEST_F(DirectExchangeTest, EndsOnlyTheConnectionOfAPlayerWhoseSignalIsBroken) {
    const std::uint32_t player = addPlayer(network.addHost(Kind::Open));
    const std::uint32_t friendly = addPlayer(network.addHost(Kind::Open));
    const std::uint32_t hostile = addPlayer(network.addHost(Kind::Open));
    get(player).exchange->connect(friendly);
    expectPlay(player, friendly);

    const std::string key(64, 'a');
    const std::vector<std::string> broken{
        "", "[]", R"({"attempt": 0, "key": ")" + key + R"(", "addresses": []})", R"({"attempt": 1, "key": "abcd", "addresses": []})", R"({"attempt": 1, "key": ")" + std::string(64, '0') + R"(", "addresses": []})", R"({"attempt": 1, "key": ")" + key + R"(", "addresses": ["router.example.com:80"]})", R"({"attempt": 1, "key": ")" + key + R"(", "addresses": ["203.0.113.1:1", "203.0.113.1:2", "203.0.113.1:3", "203.0.113.1:4", "203.0.113.1:5", "203.0.113.1:6", "203.0.113.1:7", "203.0.113.1:8", "203.0.113.1:9"]})",
    };
    for (const std::string& text : broken) {
        SCOPED_TRACE(text);
        get(player).exchange->signal(hostile, text);
        EXPECT_EQ(waitFor(player, 1), Lines{"failed 3 badData"});
    }

    expectMessages(player, friendly);
}

} // namespace haylen::net
