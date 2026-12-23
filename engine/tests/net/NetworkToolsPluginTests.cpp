#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/MatchReplay.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/NetworkConditions.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "haylen/net/StateReplicator.hpp"
#include "haylen/net/StateSchema.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::net {

// The tools of the network of a running app whose match has two members, the first of which the watch of the app follows.
class NetworkToolsPluginTest : public ::testing::Test {
  protected:
    void SetUp() override {
        peers.push_back(watch().watch(network->addPeer(Peer::Role::Member)));
        peers.push_back(network->addPeer(Peer::Role::Member));
        frame();
    }

    void TearDown() override {
        peers.clear();
    }

    [[nodiscard]] PeerWatch& watch() {
        return fixture.engine().getService<NetPlugin>().getPeerWatch();
    }

    [[nodiscard]] debug::DebugPlugin& tools() {
        return fixture.engine().getService<debug::DebugPlugin>();
    }

    void frame() {
        network->advance(1.0 / 60.0);
        fixture.frames(1);
        peers[0].receive([](const Peer::Event&) {});
    }

    [[nodiscard]] std::string run(std::string_view line) {
        const debug::Console::Result result = tools().getConsole().run(line);
        EXPECT_TRUE(result.ok) << result.output;
        return result.output;
    }

    [[nodiscard]] std::string valueAt(std::string_view path, std::string_view key) {
        debug::Inspector::Listing listing;
        tools().getInspector().list(debug::Inspector::splitPath(path), listing);
        const auto found = std::ranges::find(listing.entries, key, &debug::Inspector::Entry::key);
        return found == listing.entries.end() ? std::string("missing") : found->value;
    }

    // The bytes of the only recording in the storage of the app.
    [[nodiscard]] std::vector<std::byte> readRecording() {
        storage::UserStorage& storage = fixture.engine().getStorage();
        EXPECT_TRUE(fixture.frameUntil([&storage] { return storage.list("match-recordings").size() == 1; }));
        const std::vector<std::string> files = storage.list("match-recordings");
        if (files.empty()) {
            return {};
        }

        const std::vector<std::uint8_t> bytes = storage.read("match-recordings/" + files.front());
        const std::span<const std::byte> view = std::as_bytes(std::span(bytes));
        return {view.begin(), view.end()};
    }

    test::EngineFixture fixture;
    std::shared_ptr<LocalNetwork> network = LocalNetwork::create({});
    std::vector<Peer> peers;
};

TEST_F(NetworkToolsPluginTest, StepsThroughTheProfilesFromTheConsole) {
    for (const NetworkConditions::Profile profile : {NetworkConditions::Profile::Wifi, NetworkConditions::Profile::Mobile, NetworkConditions::Profile::Poor, NetworkConditions::Profile::None}) {
        static_cast<void>(run("network next"));
        EXPECT_EQ(watch().getConditions(), NetworkConditions::get(profile));
    }

    EXPECT_EQ(run("network mobile"), "The network simulates \"mobile\", 40 ms of latency, up to 30 ms of jitter, 1% loss and 500.0 KB/s.");
    EXPECT_FALSE(tools().getConsole().run("network fast").ok);
}

TEST_F(NetworkToolsPluginTest, ShowsTheSimulatedNetworkInItsWindow) {
    static_cast<void>(run("network window"));
    fixture.frames(2);
    const std::shared_ptr<ui::Gui> gui = tools().findWindow("Network");
    ASSERT_NE(gui, nullptr);

    static_cast<void>(run("network poor"));
    fixture.frames(1);
    const std::optional<core::Json> profile = gui->getProperties("profile");
    ASSERT_TRUE(profile.has_value());
    EXPECT_EQ(profile->at("selected"), "poor");
}

TEST_F(NetworkToolsPluginTest, WritesTheRecordingOfAPeerThatLeavesWhileItRecords) {
    static_cast<void>(run("network record"));
    frame();
    peers.erase(peers.begin());
    const std::shared_ptr<MatchReplay> replay = MatchReplay::create(readRecording());
    EXPECT_EQ(replay->addPeer().getLocalPlayer(), 1U);
}

TEST_F(NetworkToolsPluginTest, WritesTheRecordingOnceItStops) {
    static_cast<void>(run("network record"));
    frame();
    static_cast<void>(run("network record"));
    EXPECT_GT(MatchReplay::create(readRecording())->getLength(), 0.0);
}

TEST_F(NetworkToolsPluginTest, LeavesTheRecordingOfTheAppAlone) {
    static_cast<void>(run("network record"));
    watch().startRecording(peers[0].getClient());
    frame();
    static_cast<void>(run("network record"));
    EXPECT_GT(MatchReplay::create(readRecording())->getLength(), 0.0);
    EXPECT_GT(MatchReplay::create(watch().stopRecording(peers[0].getClient()))->getLength(), 0.0);
}

// A peer that came to carry the session of a lobby while the tool recorded it.
TEST_F(NetworkToolsPluginTest, StopsTheRecordingOfAPeerThatCarriesAnotherSession) {
    static_cast<void>(run("network record"));
    watch().setCarrier(peers[0]);
    static_cast<void>(run("network record"));
    EXPECT_FALSE(watch().isRecording(peers[0].getClient(), PeerWatch::Recorder::Tools));
    EXPECT_FALSE(readRecording().empty());
}

TEST_F(NetworkToolsPluginTest, EditsTheConditionsInTheInspector) {
    tools().getInspector().set(debug::Inspector::splitPath("network.conditions.latency"), "0.25");
    EXPECT_DOUBLE_EQ(watch().getConditions().latency, 0.25);
    EXPECT_EQ(valueAt("network", "conditions"), "custom");
    EXPECT_THROW(tools().getInspector().set(debug::Inspector::splitPath("network.conditions.loss"), "2"), std::invalid_argument);
    EXPECT_EQ(valueAt("network.conditions", "loss"), "0");
}

TEST_F(NetworkToolsPluginTest, ListsTheObjectsOfTheReplicators) {
    StateSchema schema;
    schema.add({.name = "crate", .fields = {{.name = "place", .kind = StateSchema::FieldKind::Vec2}}});
    auto replicator = std::make_shared<StateReplicator>(StateReplicator::Options{.schema = schema, .authority = true, .localPlayer = 1});
    replicator->addPlayer(2);
    const std::uint32_t crate = replicator->addObject(0, {.owner = 2});
    replicator->setValue(crate, 0, core::Variant::fromVec2({3.0F, 4.5F}));
    fixture.engine().getService<NetPlugin>().watchReplicator(replicator);

    const std::string path = "network.replicators.1.objects." + std::to_string(crate);
    EXPECT_EQ(valueAt("network.replicators.1.objects", std::to_string(crate)), "crate");
    EXPECT_EQ(valueAt(path, "owner"), "Player 2");
    EXPECT_EQ(valueAt(path + ".fields", "place"), "(3, 4.5)");

    replicator.reset();
    EXPECT_EQ(valueAt("network", "replicators"), "0 replicators");
}

} // namespace haylen::net
