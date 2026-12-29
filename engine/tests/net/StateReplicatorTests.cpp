#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/net/LobbyConnection.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/StateReplicator.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::net {

class StateReplicatorTest : public ::testing::Test {
  protected:
    using Kind = StateSchema::FieldKind;
    using Audience = StateSchema::Audience;
    using Writer = StateSchema::Writer;
    using EventKind = StateReplicator::EventKind;

    // The fields of the type `unit`, by their indices.
    static constexpr std::size_t kPosition = 0;
    static constexpr std::size_t kHealth = 1;
    static constexpr std::size_t kTitle = 2;
    static constexpr std::size_t kAmmunition = 3;
    static constexpr std::size_t kAim = 4;

    // An object of the app whose properties the registry of types describes.
    struct Marker {
        math::Vec2 position;
        std::int32_t health = 0;

        static void describe(core::TypeBuilder<Marker>& type) {
            type.name("Marker");
            type.field<&Marker::position>("position", {.flags = {.serialize = true}});
            type.field<&Marker::health>("health", {.flags = {.serialize = true}});
        }
    };

    static StateSchema makeSchema() {
        StateSchema schema;
        schema.add({.name = "unit", .fields = {{.name = "position", .kind = Kind::Vec2, .min = -1000.0, .max = 1000.0, .precision = 0.01, .interpolate = true, .snapDistance = 50.0}, {.name = "health", .kind = Kind::Integer, .min = 0.0, .max = 100.0, .notify = true}, {.name = "title", .kind = Kind::String, .maxSize = 16}, {.name = "ammunition", .kind = Kind::Integer, .min = 0.0, .max = 999.0, .audience = Audience::Owner}, {.name = "aim", .precision = 0.01, .writer = Writer::Owner}}, .position = "position"});
        return schema;
    }

    // One player of a match, with its replicator, its peer and the events that its updates told.
    struct Player {
        Peer peer;
        StateReplicator state;
        std::vector<StateReplicator::Event> events;

        [[nodiscard]] std::size_t count(EventKind kind) const {
            return static_cast<std::size_t>(std::ranges::count(events, kind, &StateReplicator::Event::kind));
        }
    };

    // A server and its clients over the local network, which run 60 steps in a second. The server is the player 1 and the clients follow it.
    class Match final {
      public:
        Match(const LocalNetwork::Options& options, std::size_t clients, const StateReplicator::PlayerOptions& settings = {}) : network(LocalNetwork::create(options)) {
            players.push_back({.peer = network->addPeer(Peer::Role::Server), .state = StateReplicator({.schema = makeSchema(), .authority = true}), .events = {}});
            for (std::size_t index = 0; index < clients; ++index) {
                join(settings);
            }
        }

        Player& join(const StateReplicator::PlayerOptions& settings = {}) {
            Peer peer = network->addPeer(Peer::Role::Client);
            const std::uint32_t id = peer.getLocalPlayer();
            StateReplicator state({.schema = makeSchema(), .localPlayer = id});
            state.addPlayer(1);
            players[0].state.addPlayer(id, settings);
            players.push_back({.peer = std::move(peer), .state = std::move(state), .events = {}});
            return players.back();
        }

        // Every player reads its packets, shows the state some steps back, captures the step and sends.
        void run(std::size_t steps, double delay = 0.0) {
            for (std::size_t index = 0; index < steps; ++index) {
                ++step;
                network->advance(1.0 / 60.0);
                for (Player& player : players) {
                    advance(player, delay);
                }
            }
        }

        [[nodiscard]] StateReplicator& getServer() {
            return players[0].state;
        }
        [[nodiscard]] Player& getClient(std::size_t index = 0) {
            return players[index + 1];
        }

        std::uint64_t step = 0;

      private:
        void advance(Player& player, double delay) const {
            // clang-format off
            player.peer.receive([&player](const Peer::Event& event) {
                if (event.kind == Peer::EventKind::Received) {
                    player.state.read(event.player, event.data);
                }
            });
            // clang-format on

            player.state.update(static_cast<double>(step) - delay);
            player.events.insert(player.events.end(), player.state.getEvents().begin(), player.state.getEvents().end());
            player.state.capture(step);
            const std::uint32_t local = player.peer.getLocalPlayer();
            for (std::uint32_t other = 1; other <= players.size(); ++other) {
                if (other != local && player.state.hasPlayer(other)) {
                    send(player, other);
                }
            }
        }

        static void send(Player& player, std::uint32_t other) {
            for (std::span<const std::byte> packet = player.state.write(other); !packet.empty(); packet = player.state.write(other)) {
                EXPECT_LE(packet.size(), StateReplicator::Options().packetSize);
                player.peer.send(other, Peer::Channel::Unreliable, packet);
            }
        }

        std::shared_ptr<LocalNetwork> network;
        std::deque<Player> players;
    };

    static core::Variant at(float x, float y) {
        return core::Variant::fromVec2({x, y});
    }

    static core::Variant whole(std::int64_t value) {
        return core::Variant::fromInteger(value);
    }

    // Moves the packets of one step from a replicator to another without a network, and returns how many there were.
    static std::size_t carry(StateReplicator& from, std::uint32_t fromPlayer, StateReplicator& to, std::uint32_t toPlayer) {
        std::size_t count = 0;
        for (std::span<const std::byte> packet = from.write(toPlayer); !packet.empty(); packet = from.write(toPlayer)) {
            to.read(fromPlayer, packet);
            ++count;
        }

        return count;
    }
};

TEST_F(StateReplicatorTest, SharesTheObjectsWithEveryPlayer) {
    Match match({}, 2);
    StateReplicator& server = match.getServer();
    const std::uint32_t object = server.addObject(0);
    server.setValue(object, kPosition, at(10.5F, -3.25F));
    server.setValue(object, kHealth, whole(80));
    server.setValue(object, kTitle, core::Variant::fromString("Scout"));
    match.run(10);

    for (std::size_t index = 0; index < 2; ++index) {
        Player& client = match.getClient(index);
        ASSERT_TRUE(client.state.hasObject(object));
        EXPECT_EQ(client.state.getObjects(), std::vector<std::uint32_t>{object});
        EXPECT_EQ(client.count(EventKind::Created), 1U);
        EXPECT_NEAR(client.state.getValue(object, kPosition).getVec2().x, 10.5F, 0.006F);
        EXPECT_EQ(client.state.getValue(object, kHealth).getInteger(), 80);
        EXPECT_EQ(client.state.getValue(object, kTitle).getString(), "Scout");
        EXPECT_EQ(client.state.getValue(object, kPosition), server.getValue(object, kPosition));
    }
}

TEST_F(StateReplicatorTest, ReachesTheSameStateThroughLatencyJitterAndLoss) {
    Match match({.latency = 0.05, .jitter = 0.03, .loss = 0.25F, .seed = 5}, 3);
    StateReplicator& server = match.getServer();
    math::Random random(9);
    std::vector<std::uint32_t> objects;
    for (int index = 0; index < 200; ++index) {
        objects.push_back(server.addObject(0));
    }

    for (int round = 0; round < 180; ++round) {
        for (const std::uint32_t object : objects) {
            if (random.nextFloat() < 0.3F) {
                server.setValue(object, kPosition, at((random.nextFloat() * 1000.0F) - 500.0F, random.nextFloat() * 100.0F));
                server.setValue(object, kHealth, whole(static_cast<std::int64_t>(random.nextFloat() * 100.0F)));
            }
        }

        // Objects leave and appear while the others move.
        if (round % 6 == 0) {
            server.removeObject(objects.front());
            objects.erase(objects.begin());
            objects.push_back(server.addObject(0));
        }

        match.run(1);
    }

    match.run(120);
    std::ranges::sort(objects);
    for (std::size_t index = 0; index < 3; ++index) {
        Player& client = match.getClient(index);
        ASSERT_EQ(client.state.getObjects(), objects);
        for (const std::uint32_t object : objects) {
            EXPECT_EQ(client.state.getValue(object, kPosition), server.getValue(object, kPosition));
            EXPECT_EQ(client.state.getValue(object, kHealth), server.getValue(object, kHealth));
        }

        EXPECT_EQ(server.getStats(static_cast<std::uint32_t>(index + 2)).waitingObjects, 0U);
    }
}

TEST_F(StateReplicatorTest, GoesQuietOnceEveryPlayerHasTheState) {
    Match match({.latency = 0.02}, 1);
    static_cast<void>(match.getServer().addObject(0));
    match.run(60);
    const std::uint64_t sent = match.getServer().getStats(2).sentBytes;
    const std::uint64_t confirmed = match.getClient().state.getStats(1).sentBytes;
    match.run(60);
    EXPECT_EQ(match.getServer().getStats(2).sentBytes, sent);
    EXPECT_EQ(match.getClient().state.getStats(1).sentBytes, confirmed);
}

TEST_F(StateReplicatorTest, KeepsWithinTheBandwidthOfAPlayer) {
    Match match({.latency = 0.03}, 1, {.bytesPerStep = 120.0});
    StateReplicator& server = match.getServer();
    std::vector<std::uint32_t> objects;
    for (int index = 0; index < 300; ++index) {
        objects.push_back(server.addObject(0));
    }

    for (int round = 1; round <= 300; ++round) {
        for (const std::uint32_t object : objects) {
            server.setValue(object, kPosition, at(static_cast<float>(round) * 0.5F, static_cast<float>(object)));
        }

        match.run(1);
    }

    const StateReplicator::Stats stats = server.getStats(2);
    EXPECT_LE(stats.sentBytes, (301U * 120U) + StateReplicator::Options().packetSize);
    EXPECT_GT(stats.waitingObjects, 0U);

    // Every object gets its turn, since the urgency of the ones that wait grows.
    for (const std::uint32_t object : objects) {
        ASSERT_TRUE(match.getClient().state.hasObject(object));
        EXPECT_GT(match.getClient().state.getValue(object, kPosition).getVec2().x, 100.0F);
    }
}

TEST_F(StateReplicatorTest, ABoundThatComesLaterHoldsAtOnce) {
    Match match({}, 1);
    StateReplicator& server = match.getServer();
    std::vector<std::uint32_t> objects;
    for (int index = 0; index < 100; ++index) {
        objects.push_back(server.addObject(0));
    }

    float place = 0.0F;
    // clang-format off
    const auto moveFor = [&](int steps) {
        const StateReplicator::Stats before = server.getStats(2);
        for (int round = 0; round < steps; ++round) {
            place += 0.5F;
            for (const std::uint32_t object : objects) {
                server.setValue(object, kPosition, at(place, static_cast<float>(object)));
            }

            match.run(1);
        }

        return server.getStats(2).sentBytes - before.sentBytes;
    };
    // clang-format on

    const std::uint64_t whole = moveFor(60);
    server.setBytesPerStep(2, 50.0);
    const std::uint64_t bounded = moveFor(60);
    EXPECT_LE(bounded, 61U * 50U);
    EXPECT_GE(bounded, 50U * 50U);

    server.setBytesPerStep(2, 0.0);
    EXPECT_GT(moveFor(60), whole / 2);
    EXPECT_THROW(server.setBytesPerStep(2, -1.0), std::invalid_argument);
}

TEST_F(StateReplicatorTest, SendsTheUrgentObjectsMoreOften) {
    Match match({}, 1, {.bytesPerStep = 100.0});
    StateReplicator& server = match.getServer();
    const std::uint32_t urgent = server.addObject(0, {.priority = 20.0});
    std::vector<std::uint32_t> others;
    for (int index = 0; index < 100; ++index) {
        others.push_back(server.addObject(0));
    }

    match.run(100);
    std::size_t urgentSteps = 0;
    std::size_t otherSteps = 0;
    for (int round = 1; round <= 100; ++round) {
        server.setValue(urgent, kPosition, at(static_cast<float>(round), 0.0F));
        for (const std::uint32_t object : others) {
            server.setValue(object, kPosition, at(static_cast<float>(round), 1.0F));
        }

        const std::optional<std::uint64_t> urgentBefore = match.getClient().state.getNewestStep(urgent);
        const std::optional<std::uint64_t> otherBefore = match.getClient().state.getNewestStep(others.front());
        match.run(1);
        urgentSteps += match.getClient().state.getNewestStep(urgent) != urgentBefore ? 1U : 0U;
        otherSteps += match.getClient().state.getNewestStep(others.front()) != otherBefore ? 1U : 0U;
    }

    EXPECT_GT(urgentSteps, otherSteps * 3);
}

TEST_F(StateReplicatorTest, AMovingObjectTakesFewBytes) {
    Match match({.latency = 0.05}, 1);
    StateReplicator& server = match.getServer();
    std::vector<std::uint32_t> objects;
    for (int index = 0; index < 100; ++index) {
        objects.push_back(server.addObject(0));
    }

    match.run(30);
    const StateReplicator::Stats before = server.getStats(2);
    for (int round = 1; round <= 60; ++round) {
        for (const std::uint32_t object : objects) {
            server.setValue(object, kPosition, at(static_cast<float>(round) * 0.08F, static_cast<float>(object)));
        }

        match.run(1);
    }

    const StateReplicator::Stats after = server.getStats(2);
    const double bytes = static_cast<double>(after.sentBytes - before.sentBytes) / static_cast<double>(after.sentObjects - before.sentObjects);
    EXPECT_LT(bytes, 8.0);
}

// A slow line confirms a state late, and the changes since it still travel alone instead of the whole object.
TEST_F(StateReplicatorTest, AMovingObjectTakesFewBytesOnASlowLineToo) {
    Match match({.latency = 0.4}, 1);
    StateReplicator& server = match.getServer();
    std::vector<std::uint32_t> objects;
    for (int index = 0; index < 100; ++index) {
        objects.push_back(server.addObject(0));
        server.setValue(objects.back(), kTitle, core::Variant::fromString("The first one"));
    }

    StateReplicator::Stats before;
    for (int round = 1; round <= 240; ++round) {
        for (const std::uint32_t object : objects) {
            server.setValue(object, kPosition, at(static_cast<float>(round) * 0.08F, static_cast<float>(object)));
        }

        match.run(1);
        before = round == 120 ? server.getStats(2) : before;
    }

    const StateReplicator::Stats after = server.getStats(2);
    const double bytes = static_cast<double>(after.sentBytes - before.sentBytes) / static_cast<double>(after.sentObjects - before.sentObjects);
    EXPECT_LT(bytes, 12.0);
}

TEST_F(StateReplicatorTest, SharesOnlyTheObjectsNearThePlayer) {
    Match match({}, 1);
    StateReplicator& server = match.getServer();
    server.setViewpoint(2, math::Vec3{0.0F, 0.0F, 0.0F});
    const std::uint32_t object = server.addObject(0, {.radius = 100.0});
    server.setValue(object, kPosition, at(150.0F, 0.0F));
    match.run(10);
    StateReplicator& client = match.getClient().state;
    EXPECT_FALSE(client.hasObject(object));

    server.setValue(object, kPosition, at(90.0F, 0.0F));
    match.run(10);
    EXPECT_TRUE(client.hasObject(object));

    // An object keeps a margin past its radius, so one at the edge does not come and go.
    server.setValue(object, kPosition, at(105.0F, 0.0F));
    match.run(10);
    EXPECT_TRUE(client.hasObject(object));

    server.setValue(object, kPosition, at(120.0F, 0.0F));
    match.run(10);
    EXPECT_FALSE(client.hasObject(object));
    EXPECT_FALSE(match.getClient().events.back().destroyed);
    EXPECT_EQ(match.getClient().events.back().kind, EventKind::Removed);

    server.setViewpoint(2, math::Vec3{100.0F, 0.0F, 0.0F});
    match.run(10);
    EXPECT_TRUE(client.hasObject(object));
    EXPECT_EQ(match.getClient().count(EventKind::Created), 2U);
    EXPECT_EQ(client.getValue(object, kPosition), server.getValue(object, kPosition));
}

TEST_F(StateReplicatorTest, SharesTheObjectsOfTheGroupsOfThePlayer) {
    Match match({}, 2);
    StateReplicator& server = match.getServer();
    server.setPlayerGroups(2, 0b01);
    server.setPlayerGroups(3, 0b10);
    const std::uint32_t secret = server.addObject(0, {.groups = 0b01});
    const std::uint32_t open = server.addObject(0);
    match.run(10);
    EXPECT_EQ(match.getClient(0).state.getObjects(), (std::vector<std::uint32_t>{secret, open}));
    EXPECT_EQ(match.getClient(1).state.getObjects(), std::vector<std::uint32_t>{open});

    server.setGroups(secret, 0b10);
    match.run(10);
    EXPECT_FALSE(match.getClient(0).state.hasObject(secret));
    EXPECT_TRUE(match.getClient(1).state.hasObject(secret));
}

TEST_F(StateReplicatorTest, TellsWhichPlayersReceiveAnObject) {
    Match match({}, 2);
    StateReplicator& server = match.getServer();
    server.setPlayerGroups(2, 0b01);
    const std::uint32_t object = server.addObject(0, {.groups = 0b01});
    EXPECT_FALSE(server.isRelevant(object, 2));

    match.run(1);
    EXPECT_TRUE(server.isRelevant(object, 2));
    EXPECT_FALSE(server.isRelevant(object, 3));

    // A change counts once the next step is written, as it does for the player.
    server.setGroups(object, 0b10);
    server.setPlayerGroups(3, 0b10);
    EXPECT_TRUE(server.isRelevant(object, 2));
    match.run(1);
    EXPECT_FALSE(server.isRelevant(object, 2));
    EXPECT_TRUE(server.isRelevant(object, 3));

    server.removeObject(object);
    EXPECT_THROW(static_cast<void>(server.isRelevant(object, 3)), std::invalid_argument);
    const std::uint32_t next = server.addObject(0);
    EXPECT_FALSE(server.isRelevant(next, 3));
    EXPECT_THROW(static_cast<void>(server.isRelevant(next, 9)), std::invalid_argument);
}

TEST_F(StateReplicatorTest, TellsWhetherAPlayerHoldsTheNewestState) {
    Match match({.latency = 0.05}, 1);
    StateReplicator& server = match.getServer();
    const std::uint32_t object = server.addObject(0);
    server.setValue(object, kPosition, at(10.0F, 0.0F));
    match.run(4);
    EXPECT_FALSE(server.isConfirmed(object, 2));
    match.run(20);
    EXPECT_TRUE(server.isConfirmed(object, 2));

    server.setValue(object, kPosition, at(20.0F, 0.0F));
    match.run(4);
    EXPECT_FALSE(server.isConfirmed(object, 2));
    match.run(20);
    EXPECT_TRUE(server.isConfirmed(object, 2));
    EXPECT_EQ(match.getClient().state.getNewestValue(object, kPosition), server.getValue(object, kPosition));
}

TEST_F(StateReplicatorTest, TellsOnlyTheOwnerWhatIsItsOwn) {
    Match match({}, 2);
    StateReplicator& server = match.getServer();
    const std::uint32_t object = server.addObject(0, {.owner = 2});
    server.setValue(object, kAmmunition, whole(30));
    match.run(10);
    EXPECT_EQ(match.getClient(0).state.getValue(object, kAmmunition).getInteger(), 30);
    EXPECT_EQ(match.getClient(1).state.getValue(object, kAmmunition).getInteger(), 0);

    // The state of the next owner starts whole, and the earlier owner loses what was its own.
    server.setOwner(object, 3);
    server.setValue(object, kAmmunition, whole(12));
    match.run(10);
    EXPECT_EQ(match.getClient(0).state.getValue(object, kAmmunition).getInteger(), 0);
    EXPECT_EQ(match.getClient(1).state.getValue(object, kAmmunition).getInteger(), 12);
    EXPECT_EQ(match.getClient(0).count(EventKind::OwnerChanged), 1U);
    EXPECT_EQ(match.getClient(0).state.getOwner(object), std::optional<std::uint32_t>(3));
}

TEST_F(StateReplicatorTest, CarriesTheFieldsOfAnOwnerThroughTheAuthority) {
    Match match({.latency = 0.03, .jitter = 0.02, .loss = 0.2F, .seed = 3}, 2);
    StateReplicator& server = match.getServer();
    const std::uint32_t object = server.addObject(0, {.owner = 2});
    match.run(20);
    StateReplicator& owner = match.getClient(0).state;
    StateReplicator& other = match.getClient(1).state;
    EXPECT_TRUE(owner.isWritable(object, kAim));
    EXPECT_FALSE(owner.isWritable(object, kHealth));
    EXPECT_FALSE(server.isWritable(object, kAim));
    EXPECT_FALSE(other.isWritable(object, kAim));

    for (int round = 1; round <= 60; ++round) {
        owner.setValue(object, kAim, core::Variant::fromNumber(round * 0.05));
        server.setValue(object, kHealth, whole(round));
        match.run(1);
    }

    match.run(60);
    EXPECT_NEAR(server.getValue(object, kAim).getNumber(), 3.0, 1e-9);
    EXPECT_NEAR(other.getValue(object, kAim).getNumber(), 3.0, 1e-9);
    EXPECT_NEAR(owner.getValue(object, kAim).getNumber(), 3.0, 1e-9);
    EXPECT_EQ(owner.getValue(object, kHealth).getInteger(), 60);

    // A player that leaves gives up its objects, whose fields the authority then writes.
    server.removePlayer(2);
    EXPECT_EQ(server.getOwner(object), std::nullopt);
    EXPECT_TRUE(server.isWritable(object, kAim));
    server.setValue(object, kAim, core::Variant::fromNumber(1.0));
}

TEST_F(StateReplicatorTest, FollowsAnObjectThatGoesBetweenOwners) {
    Match match({.latency = 0.04, .jitter = 0.02, .loss = 0.2F, .seed = 21}, 2);
    StateReplicator& server = match.getServer();
    const std::uint32_t object = server.addObject(0, {.owner = 2});
    match.run(60);
    for (int round = 0; round < 12; ++round) {
        const std::uint32_t player = 2 + static_cast<std::uint32_t>(round % 2);
        server.setOwner(object, player);

        // Some changes come faster than the news of them travels.
        match.run(round % 3 == 0 ? 2 : 40);
        StateReplicator& owner = match.getClient(player - 2).state;
        if (owner.isWritable(object, kAim)) {
            owner.setValue(object, kAim, core::Variant::fromNumber(round));
        }
    }

    match.run(90);
    match.getClient(1).state.setValue(object, kAim, core::Variant::fromNumber(-7.5));
    match.run(60);
    EXPECT_NEAR(server.getValue(object, kAim).getNumber(), -7.5, 1e-9);
    EXPECT_NEAR(match.getClient(0).state.getValue(object, kAim).getNumber(), -7.5, 1e-9);
}

TEST_F(StateReplicatorTest, ShowsTheStatesBetweenTwoSteps) {
    StateReplicator server({.schema = makeSchema(), .authority = true});
    StateReplicator client({.schema = makeSchema(), .localPlayer = 2});
    server.addPlayer(2);
    client.addPlayer(1);
    const std::uint32_t object = server.addObject(0);
    for (std::uint64_t step = 1; step <= 10; ++step) {
        server.setValue(object, kPosition, at(static_cast<float>(step), 0.0F));
        server.setValue(object, kHealth, whole(static_cast<std::int64_t>(step)));
        server.capture(step);
        carry(server, 1, client, 2);
    }

    client.update(7.25);
    EXPECT_NEAR(client.getValue(object, kPosition).getVec2().x, 7.25F, 0.01F);
    EXPECT_EQ(client.getValue(object, kHealth).getInteger(), 7);
    EXPECT_NEAR(client.getNewestValue(object, kPosition).getVec2().x, 10.0F, 0.01F);
    EXPECT_EQ(client.getNewestStep(object), std::optional<std::uint64_t>(10));

    // Past the newest state, the object goes on for a bounded time.
    client.update(12.0);
    EXPECT_NEAR(client.getValue(object, kPosition).getVec2().x, 12.0F, 0.03F);
    client.update(100.0);
    EXPECT_NEAR(client.getValue(object, kPosition).getVec2().x, 16.0F, 0.07F);
}

TEST_F(StateReplicatorTest, NeitherSlidesBeforeAMoveNorPassesTheStop) {
    StateReplicator server({.schema = makeSchema(), .authority = true});
    StateReplicator client({.schema = makeSchema(), .localPlayer = 2});
    server.addPlayer(2);
    client.addPlayer(1);
    const std::uint32_t object = server.addObject(0);

    // The object moves from the step 60 to the step 70, and both directions of the packets arrive.
    for (std::uint64_t step = 1; step <= 100; ++step) {
        const auto moved = static_cast<float>(std::clamp<std::int64_t>(static_cast<std::int64_t>(step) - 60, 0, 10));
        server.setValue(object, kPosition, at(moved, 0.0F));
        server.capture(step);
        client.capture(step);
        carry(server, 1, client, 2);
        carry(client, 2, server, 1);
    }

    for (double time = 20.0; time <= 60.0; time += 0.5) {
        client.update(time);
        EXPECT_NEAR(client.getValue(object, kPosition).getVec2().x, 0.0F, 0.01F) << time;
    }

    client.update(65.5);
    EXPECT_NEAR(client.getValue(object, kPosition).getVec2().x, 5.5F, 0.02F);
    for (double time = 70.0; time <= 110.0; time += 0.5) {
        client.update(time);
        EXPECT_NEAR(client.getValue(object, kPosition).getVec2().x, 10.0F, 0.01F) << time;
    }
}

TEST_F(StateReplicatorTest, JumpsOverATeleport) {
    StateReplicator server({.schema = makeSchema(), .authority = true});
    StateReplicator client({.schema = makeSchema(), .localPlayer = 2});
    server.addPlayer(2);
    client.addPlayer(1);
    const std::uint32_t object = server.addObject(0);
    server.capture(1);
    carry(server, 1, client, 2);
    server.setValue(object, kPosition, at(500.0F, 0.0F));
    server.capture(2);
    carry(server, 1, client, 2);

    client.update(1.9);
    EXPECT_EQ(client.getValue(object, kPosition).getVec2().x, 0.0F);
    client.update(2.0);
    EXPECT_NEAR(client.getValue(object, kPosition).getVec2().x, 500.0F, 0.01F);
}

TEST_F(StateReplicatorTest, TellsOfObjectsAndChangesAtTheTimeThatShows) {
    StateReplicator server({.schema = makeSchema(), .authority = true});
    StateReplicator client({.schema = makeSchema(), .localPlayer = 2});
    server.addPlayer(2);
    client.addPlayer(1);
    std::uint32_t object = 0;
    for (std::uint64_t step = 1; step <= 40; ++step) {
        if (step == 10) {
            object = server.addObject(0);
        } else if (step == 20) {
            server.setValue(object, kHealth, whole(5));
        } else if (step == 31) {
            server.removeObject(object);
        }

        server.capture(step);
        carry(server, 1, client, 2);
    }

    client.update(9.5);
    EXPECT_TRUE(client.getEvents().empty());
    EXPECT_FALSE(client.hasObject(object));
    client.update(10.0);
    ASSERT_EQ(client.getEvents().size(), 1U);
    EXPECT_EQ(client.getEvents()[0].kind, EventKind::Created);
    client.update(19.5);
    EXPECT_TRUE(client.getEvents().empty());
    client.update(20.0);
    ASSERT_EQ(client.getEvents().size(), 1U);
    EXPECT_EQ(client.getEvents()[0].kind, EventKind::Changed);
    EXPECT_EQ(client.getEvents()[0].field, kHealth);

    client.update(35.0);
    ASSERT_EQ(client.getEvents().size(), 1U);
    EXPECT_EQ(client.getEvents()[0].kind, EventKind::Removed);
    EXPECT_TRUE(client.getEvents()[0].destroyed);
    EXPECT_EQ(client.getValue(object, kHealth).getInteger(), 5);
    client.update(36.0);
    EXPECT_FALSE(client.hasObject(object));
    EXPECT_THROW(static_cast<void>(client.getValue(object, kHealth)), std::invalid_argument);
}

TEST_F(StateReplicatorTest, APlayerJoinsInTheMiddleOfTheMatch) {
    Match match({.latency = 0.02, .loss = 0.1F}, 1);
    StateReplicator& server = match.getServer();
    std::vector<std::uint32_t> objects;
    for (int index = 0; index < 400; ++index) {
        objects.push_back(server.addObject(0));
        server.setValue(objects.back(), kTitle, core::Variant::fromString("Unit"));
        server.setValue(objects.back(), kPosition, at(static_cast<float>(index), 1.0F));
    }

    match.run(120);
    match.join();
    match.run(60);
    StateReplicator& late = match.getClient(1).state;
    ASSERT_EQ(late.getObjects(), objects);
    for (const std::uint32_t object : objects) {
        EXPECT_EQ(late.getValue(object, kTitle).getString(), "Unit");
        EXPECT_EQ(late.getValue(object, kPosition), server.getValue(object, kPosition));
    }
}

// The authority leaves a match of three. The player 2 decides from then on, and what each of the two had alone, such as an object that only the player 3 received, does not stay behind.
TEST_F(StateReplicatorTest, GoesOnWithAnotherAuthorityAfterTheFirstLeft) {
    StateReplicator first({.schema = makeSchema(), .authority = true, .localPlayer = 1});
    StateReplicator second({.schema = makeSchema(), .localPlayer = 2});
    StateReplicator third({.schema = makeSchema(), .localPlayer = 3});
    first.addPlayer(2);
    first.addPlayer(3, {.groups = 2});
    second.addPlayer(1);
    third.addPlayer(1);
    std::uint64_t step = 100;
    // clang-format off
    const auto runFirst = [&](bool reachesSecond) {
        ++step;
        first.update(static_cast<double>(step));
        first.capture(step);
        if (reachesSecond) {
            carry(first, 1, second, 2);
            second.update(static_cast<double>(step));
            second.capture(step);
        }

        carry(first, 1, third, 3);
        third.update(static_cast<double>(step));
        third.capture(step);
        carry(third, 3, first, 1);
    };
    // clang-format on

    const std::uint32_t moving = first.addObject(0, {.owner = 1});
    const std::uint32_t owned = first.addObject(0, {.owner = 3});
    const std::uint32_t secret = first.addObject(0, {.groups = 2});
    first.setValue(moving, kHealth, whole(70));
    runFirst(true);
    third.setValue(owned, kAim, core::Variant::fromNumber(1.5));
    first.setValue(moving, kPosition, at(5.0F, 0.0F));
    runFirst(true);
    runFirst(true);

    // The last step reaches the player 3 alone, which is then ahead of the next authority.
    const std::uint32_t late = first.addObject(0);
    first.setValue(moving, kPosition, at(6.0F, 0.0F));
    runFirst(false);
    const auto shown = std::make_shared<Marker>();
    core::TypeRegistry types;
    third.bind(moving, types.add<Marker>(), shown, std::array{kPosition, kHealth});

    second.changeAuthority(2);
    third.changeAuthority(2);
    second.addPlayer(3, {.objects = third.getObjects()});
    EXPECT_TRUE(second.isAuthority());
    EXPECT_EQ(second.getOwner(moving), std::nullopt);
    EXPECT_EQ(second.getOwner(owned), std::optional<std::uint32_t>(3));
    EXPECT_EQ(second.getValue(moving, kHealth).getInteger(), 70);
    EXPECT_NEAR(second.getValue(moving, kPosition).getVec2().x, 5.0F, 0.006F);
    EXPECT_NEAR(second.getValue(owned, kAim).getNumber(), 1.5, 1e-9);
    const std::uint32_t added = second.addObject(0);
    EXPECT_NE(added, late);
    EXPECT_FALSE(third.hasObject(added));

    // The clock of the next authority stands two steps behind the one of the first.
    step -= 2;
    std::vector<std::uint32_t> removed;
    second.setValue(moving, kPosition, at(7.0F, 0.0F));
    third.setValue(owned, kAim, core::Variant::fromNumber(2.5));
    for (std::uint64_t round = 1; round <= 6; ++round) {
        second.update(static_cast<double>(step + round));
        second.capture(step + round);
        carry(second, 2, third, 3);
        third.update(static_cast<double>(step + round));
        for (const StateReplicator::Event& event : third.getEvents()) {
            if (event.kind == EventKind::Removed) {
                removed.push_back(event.object);
            }
        }

        third.capture(step + 2 + round);
        carry(third, 3, second, 2);
    }

    std::ranges::sort(removed);
    EXPECT_EQ(removed, (std::vector<std::uint32_t>{secret, late}));
    EXPECT_EQ(third.getObjects(), second.getObjects());
    EXPECT_EQ(third.getOwner(moving), std::nullopt);
    EXPECT_NEAR(shown->position.x, 7.0F, 0.006F);
    EXPECT_EQ(shown->health, 70);
    EXPECT_NEAR(second.getValue(owned, kAim).getNumber(), 2.5, 1e-9);
}

// The owner of a removed object goes on sending it until it hears of the removal, which the next authority knew first.
TEST_F(StateReplicatorTest, AnObjectThatLeftStaysGoneWithTheNextAuthority) {
    StateReplicator first({.schema = makeSchema(), .authority = true, .localPlayer = 1});
    StateReplicator second({.schema = makeSchema(), .localPlayer = 2});
    StateReplicator third({.schema = makeSchema(), .localPlayer = 3});
    first.addPlayer(2);
    first.addPlayer(3);
    second.addPlayer(1);
    third.addPlayer(1);
    const std::uint32_t owned = first.addObject(0, {.owner = 3});
    first.capture(1);
    carry(first, 1, second, 2);
    carry(first, 1, third, 3);
    second.update(1.0);
    third.update(1.0);

    first.removeObject(owned);
    first.capture(2);
    carry(first, 1, second, 2);
    second.changeAuthority(2);
    third.changeAuthority(2);
    second.addPlayer(3, {.objects = third.getObjects()});
    for (std::uint64_t step = 2; step <= 5; ++step) {
        third.capture(step);
        carry(third, 3, second, 2);
        second.update(static_cast<double>(step));
        second.capture(step);
        carry(second, 2, third, 3);
        third.update(static_cast<double>(step));
    }

    EXPECT_FALSE(second.hasObject(owned));
    EXPECT_FALSE(third.hasObject(owned));
}

TEST_F(StateReplicatorTest, LooksBackAtWhatAPlayerSaw) {
    StateReplicator server({.schema = makeSchema(), .authority = true, .history = 128});
    const std::uint32_t object = server.addObject(0);
    for (std::uint64_t step = 1; step <= 100; ++step) {
        server.setValue(object, kPosition, at(static_cast<float>(step), 0.0F));
        server.capture(step);
    }

    EXPECT_NEAR(server.getValueAt(object, kPosition, 81.5).getVec2().x, 81.5F, 0.01F);
    EXPECT_NEAR(server.getValueAt(object, kPosition, 100.0).getVec2().x, 100.0F, 0.01F);
    EXPECT_NEAR(server.getValueAt(object, kPosition, 200.0).getVec2().x, 100.0F, 0.01F);
    EXPECT_NEAR(server.getValueAt(object, kPosition, 0.0).getVec2().x, 1.0F, 0.01F);
}

TEST_F(StateReplicatorTest, MovesTheObjectsThatItIsBoundTo) {
    core::TypeRegistry types;
    const core::TypeDescriptor& type = types.add<Marker>();
    StateReplicator server({.schema = makeSchema(), .authority = true});
    StateReplicator client({.schema = makeSchema(), .localPlayer = 2});
    server.addPlayer(2);
    client.addPlayer(1);
    const std::uint32_t object = server.addObject(0);
    const auto source = std::make_shared<Marker>(Marker{.position = {1.0F, 2.0F}, .health = 40});
    const auto target = std::make_shared<Marker>();
    const std::vector<std::size_t> fields{kPosition, kHealth};
    server.bind(object, type, source, fields);

    server.capture(1);
    carry(server, 1, client, 2);
    client.update(1.0);
    client.bind(object, type, target, fields);
    EXPECT_NEAR(target->position.x, 1.0F, 0.006F);
    EXPECT_EQ(target->health, 40);

    source->position.x = 9.0F;
    source->health = 39;
    server.capture(2);
    carry(server, 1, client, 2);
    client.update(1.5);
    EXPECT_NEAR(target->position.x, 5.0F, 0.01F);
    EXPECT_EQ(target->health, 40);
    client.update(2.0);
    EXPECT_NEAR(target->position.x, 9.0F, 0.01F);
    EXPECT_EQ(target->health, 39);

    client.unbind(object);
    source->health = 1;
    server.capture(3);
    carry(server, 1, client, 2);
    client.update(3.0);
    EXPECT_EQ(target->health, 39);

    const std::vector<std::size_t> missing{kTitle};
    EXPECT_THROW(client.bind(object, type, target, missing), std::invalid_argument);
}

TEST_F(StateReplicatorTest, AnOwnerGoesOnFromTheValuesOfTheAuthority) {
    StateSchema schema;
    schema.add({.name = "avatar", .fields = {{.name = "position", .kind = Kind::Vec2, .precision = 0.01, .writer = Writer::Owner}}});
    core::TypeRegistry types;
    const core::TypeDescriptor& type = types.add<Marker>();
    StateReplicator server({.schema = schema, .authority = true});
    StateReplicator client({.schema = schema, .localPlayer = 2});
    server.addPlayer(2);
    client.addPlayer(1);
    const std::uint32_t object = server.addObject(0);
    server.setValue(object, 0, at(30.0F, 40.0F));
    server.setOwner(object, 2);
    server.capture(1);
    carry(server, 1, client, 2);
    client.update(1.0);

    // The object of the app starts where the authority placed the avatar, and moves it from there.
    const auto avatar = std::make_shared<Marker>();
    const std::vector<std::size_t> fields{0};
    client.bind(object, type, avatar, fields);
    EXPECT_NEAR(avatar->position.x, 30.0F, 0.01F);
    avatar->position.x += 1.0F;
    client.capture(2);
    carry(client, 2, server, 1);
    server.update(2.0);
    EXPECT_NEAR(server.getValue(object, 0).getVec2().x, 31.0F, 0.01F);
    EXPECT_NEAR(server.getValue(object, 0).getVec2().y, 40.0F, 0.01F);
}

TEST_F(StateReplicatorTest, RefusesDamagedPacketsAndKeepsItsState) {
    StateReplicator server({.schema = makeSchema(), .authority = true});
    server.addPlayer(2);
    const std::uint32_t object = server.addObject(0, {.owner = 2});
    server.setValue(object, kTitle, core::Variant::fromString("Scout"));
    server.capture(1);
    const std::span<const std::byte> written = server.write(2);
    const std::vector<std::byte> packet(written.begin(), written.end());

    math::Random random(4);
    for (int round = 0; round < 3000; ++round) {
        StateReplicator client({.schema = makeSchema(), .localPlayer = 2});
        client.addPlayer(1);
        std::vector<std::byte> damaged = packet;
        if (round % 3 == 0) {
            damaged.resize(static_cast<std::size_t>(random.nextFloat() * static_cast<float>(damaged.size())));
        } else {
            damaged[static_cast<std::size_t>(random.nextFloat() * static_cast<float>(damaged.size() - 1))] ^= static_cast<std::byte>(1U << static_cast<unsigned>(random.nextFloat() * 7.0F));
        }

        try {
            client.read(1, damaged);
            client.update(1e9);
        } catch (const core::ContractError&) {
            EXPECT_TRUE(client.getObjects().empty());
        }
    }

    StateSchema other;
    other.add({.name = "tree", .fields = {{.name = "height"}}});
    StateReplicator stranger({.schema = other, .localPlayer = 2});
    stranger.addPlayer(1);
    EXPECT_THROW(stranger.read(1, packet), core::ContractError);
}

TEST_F(StateReplicatorTest, IgnoresWhatAPlayerWritesOnTheObjectsOfOthers) {
    StateReplicator server({.schema = makeSchema(), .authority = true});
    server.addPlayer(2);
    server.addPlayer(3);
    const std::uint32_t object = server.addObject(0, {.owner = 2});
    StateReplicator owner({.schema = makeSchema(), .localPlayer = 2});
    owner.addPlayer(1);
    server.capture(1);
    carry(server, 1, owner, 2);
    owner.update(1.0);
    owner.setValue(object, kAim, core::Variant::fromNumber(4.0));
    owner.capture(1);

    // The player 3 sends the packet of the player 2 as its own, which confirms a packet that the server sent both of them.
    static_cast<void>(server.write(3));
    const std::span<const std::byte> packet = owner.write(1);
    ASSERT_FALSE(packet.empty());
    server.read(3, packet);
    server.update(1.0);
    EXPECT_EQ(server.getValue(object, kAim).getNumber(), 0.0);
    server.read(2, packet);
    server.update(1.0);
    EXPECT_NEAR(server.getValue(object, kAim).getNumber(), 4.0, 1e-9);
}

TEST_F(StateReplicatorTest, TakesAnObjectThatGoesBetweenThePacketsOfAStep) {
    StateReplicator server({.schema = makeSchema(), .authority = true, .packetSize = 64});
    StateReplicator client({.schema = makeSchema(), .localPlayer = 2, .packetSize = 64});
    server.addPlayer(2);
    client.addPlayer(1);
    std::vector<std::uint32_t> objects;
    for (int index = 0; index < 50; ++index) {
        objects.push_back(server.addObject(0));
    }

    server.capture(1);
    client.read(1, server.write(2));

    // The object that comes takes the place of one that went, before its first state is captured.
    for (const std::uint32_t object : objects) {
        server.removeObject(object);
    }

    const std::uint32_t next = server.addObject(0);
    carry(server, 1, client, 2);

    // The confirmations of the player come back, and every object that went leaves it too.
    for (std::uint64_t step = 2; step <= 20; ++step) {
        server.capture(step);
        carry(server, 1, client, 2);
        client.update(static_cast<double>(step));
        client.capture(step);
        carry(client, 2, server, 1);
    }

    EXPECT_EQ(client.getObjects(), std::vector<std::uint32_t>{next});
}

// The page of a hidden tab keeps its connection and runs no frame, so its player confirms nothing until the person comes back.
TEST_F(StateReplicatorTest, WaitsForAPlayerThatConfirmsNothing) {
    StateReplicator server({.schema = makeSchema(), .authority = true, .maxObjects = 16});
    StateReplicator playing({.schema = makeSchema(), .localPlayer = 2, .maxObjects = 16});
    StateReplicator away({.schema = makeSchema(), .localPlayer = 3, .maxObjects = 16});
    server.addPlayer(2);
    server.addPlayer(3);
    playing.addPlayer(1);
    away.addPlayer(1);
    const std::uint32_t lasting = server.addObject(0);
    std::uint32_t passing = server.addObject(0);
    std::uint64_t step = 0;
    std::size_t allocations = 0;

    // Each step puts another object in the place of the one before, so a player always has something new to hear.
    // clang-format off
    const auto run = [&](std::uint64_t steps, bool present) {
        for (const std::uint64_t last = step + steps; step < last;) {
            ++step;
            server.removeObject(passing);
            passing = server.addObject(0);
            server.setValue(lasting, kPosition, at(static_cast<float>(step % 500), 0.0F));
            server.capture(step);
            carry(server, 1, playing, 2);
            playing.update(static_cast<double>(step));
            playing.capture(step);
            carry(playing, 2, server, 1);
            if (present) {
                carry(server, 1, away, 3);
                away.update(static_cast<double>(step));
                away.capture(step);
                carry(away, 3, server, 1);
                continue;
            }

            const test::AllocationTracker tracker;
            for (std::span<const std::byte> packet = server.write(3); !packet.empty(); packet = server.write(3)) {}
            allocations += tracker.getAllocations();
        }

        // An object that left goes with the update after the one that showed it.
        for (StateReplicator* player : {&playing, &away}) {
            player->update(static_cast<double>(step));
        }
    };
    // clang-format on
    const std::uint32_t removed = server.addObject(0);
    run(20, true);
    ASSERT_EQ(away.getObjects(), server.getObjects());
    ASSERT_TRUE(away.hasObject(removed));

    // An object takes the place of one that the player shows, and the player never confirms it.
    server.removeObject(removed);
    const std::uint32_t added = server.addObject(0);
    server.setValue(added, kHealth, whole(42));
    server.setValue(added, kPosition, at(7.0F, 8.0F));
    run(100, false);

    // The player confirmed none of the removals since then, so the objects after them wait, and only the ones before still travel.
    EXPECT_TRUE(server.isRelevant(lasting, 3));
    EXPECT_FALSE(server.isRelevant(passing, 3));
    EXPECT_TRUE(server.isRelevant(passing, 2));
    run(300, false);
    const StateReplicator::Stats before = server.getStats(3);
    allocations = 0;
    run(600, false);
    const StateReplicator::Stats after = server.getStats(3);
    EXPECT_EQ(allocations, 0U);
    EXPECT_LE(after.sentPackets - before.sentPackets, 30U);
    EXPECT_LE(after.sentBytes - before.sentBytes, 600U);
    EXPECT_EQ(playing.getObjects(), server.getObjects());
    EXPECT_TRUE(away.hasObject(removed));

    run(40, true);
    EXPECT_FALSE(away.hasObject(removed));
    EXPECT_EQ(away.getObjects(), server.getObjects());
    EXPECT_EQ(away.getValue(added, kHealth), whole(42));
    EXPECT_EQ(away.getValue(added, kPosition), server.getValue(added, kPosition));
    EXPECT_EQ(away.getValue(lasting, kPosition), server.getValue(lasting, kPosition));
}

TEST_F(StateReplicatorTest, AStepAllocatesNothingOnceWarm) {
    StateReplicator server({.schema = makeSchema(), .authority = true});
    StateReplicator client({.schema = makeSchema(), .localPlayer = 2});
    server.addPlayer(2);
    client.addPlayer(1);
    std::vector<std::uint32_t> objects;
    for (int index = 0; index < 50; ++index) {
        objects.push_back(server.addObject(0));
    }

    // clang-format off
    const auto run = [&](std::uint64_t step) {
        for (const std::uint32_t object : objects) {
            server.setValue(object, kPosition, at(static_cast<float>(step % 500), static_cast<float>(object)));
        }

        server.capture(step);
        carry(server, 1, client, 2);
        client.update(static_cast<double>(step) - 2.0);
        client.capture(step);
        carry(client, 2, server, 1);
    };
    // clang-format on

    // The sent packets fill their ring once before every buffer has its size.
    for (std::uint64_t step = 1; step <= 600; ++step) {
        run(step);
    }

    const test::AllocationTracker tracker;
    run(601);
    run(602);
    EXPECT_EQ(tracker.getAllocations(), 0U);
}

TEST_F(StateReplicatorTest, RefusesWhatOnlyTheAuthorityDoes) {
    StateReplicator client({.schema = makeSchema(), .localPlayer = 2});
    client.addPlayer(1);
    EXPECT_THROW(static_cast<void>(client.addObject(0)), std::logic_error);
    EXPECT_THROW(client.removeObject(1), std::logic_error);
    EXPECT_THROW(client.addPlayer(3), std::logic_error);
    EXPECT_THROW(client.addPlayer(1), std::invalid_argument);

    StateReplicator server({.schema = makeSchema(), .authority = true});
    server.addPlayer(2);
    const std::uint32_t object = server.addObject(0, {.owner = 2});
    EXPECT_THROW(server.setValue(object, kAim, core::Variant::fromNumber(1.0)), std::logic_error);
    EXPECT_THROW(server.setValue(object, 9, whole(1)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(server.write(2)), std::logic_error);
    server.capture(5);
    EXPECT_THROW(server.capture(5), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(server.write(7)), std::invalid_argument);
}

// A lobby holds the smallest unreliable messages, and the app puts at least a byte in front that tells a state from its other messages.
TEST_F(StateReplicatorTest, FitsItsPacketsIntoTheMessagesOfALobby) {
    StateReplicator server({.schema = makeSchema(), .authority = true});
    server.addPlayer(2);
    for (int index = 0; index < 500; ++index) {
        static_cast<void>(server.addObject(0));
    }

    server.capture(1);
    std::size_t largest = 0;
    for (std::span<const std::byte> packet = server.write(2); !packet.empty(); packet = server.write(2)) {
        largest = std::max(largest, packet.size());
    }

    EXPECT_GT(largest, 900U);
    EXPECT_LT(largest, LobbyConnection::kMaxUnreliableSize);
}

TEST_F(StateReplicatorTest, RefusesOptionsOutOfTheirRanges) {
    EXPECT_THROW(StateReplicator({.authority = true}), std::invalid_argument);
    EXPECT_THROW(StateReplicator({.schema = makeSchema()}), std::invalid_argument);
    EXPECT_THROW(StateReplicator({.schema = makeSchema(), .authority = true, .packetSize = 40}), std::invalid_argument);
    EXPECT_THROW(StateReplicator({.schema = makeSchema(), .authority = true, .history = 8}), std::invalid_argument);
    EXPECT_THROW(StateReplicator({.schema = makeSchema(), .authority = true, .extrapolation = -1.0}), std::invalid_argument);
    EXPECT_THROW(StateReplicator({.schema = makeSchema(), .authority = true, .maxObjects = 0}), std::invalid_argument);
}

} // namespace haylen::net
