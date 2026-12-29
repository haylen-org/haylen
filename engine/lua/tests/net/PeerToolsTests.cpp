#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::net {

// The tools of a match of a script whose server and client share a local network.
class PeerToolsTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            net = require('haylen.net')
            network = net.newLocalNetwork()
            server = network:addPeer('server')
            server:startRecording()
            client = network:addPeer('client')
        )");
        // clang-format on
        step(1);
    }

    // Plays frames in which both peers hear what arrived, and keeps what the server heard in the last one.
    void step(int frames) {
        for (int frame = 0; frame < frames; ++frame) {
            fixture.runLua("network:advance(1 / 60)");
            fixture.frames(1);
            fixture.runLua("heard = server:receive() client:receive()");
        }
    }

    [[nodiscard]] std::string messageOf(const std::string& call) {
        return fixture.lua("local _, failure = pcall(function() " + call + " end) return type(failure) == 'table' and failure.code .. ': ' .. failure.message or tostring(failure)");
    }

    test::LuaFixture fixture;
};

TEST_F(PeerToolsTest, SimulatesANetworkAndMeasuresTheConnections) {
    fixture.runLua("net.setConditions('mobile')");
    EXPECT_EQ(fixture.lua("local c = net.conditions() return c.profile .. ' ' .. c.latency .. ' ' .. c.bandwidth"), "mobile 0.04 500000");

    fixture.runLua("net.setConditions({latency = 0.1, jitter = 0.02}) client:send(server.localPlayer, 'Wait.')");
    EXPECT_EQ(fixture.lua("return tostring(net.conditions().profile)"), "nil");
    step(3);
    EXPECT_EQ(fixture.lua("return #heard"), "0");
    step(17);
    EXPECT_EQ(fixture.lua("local l = net.connections() return #l .. ' ' .. l[1].localPlayer .. ' ' .. l[1].role .. ' ' .. l[1].player .. ' ' .. tostring(l[1].relayed)"), "2 1 server 2 false");
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f', net.connections()[1].roundTrip, net.connections()[1].jitter)"), "0.22 0.02");

    EXPECT_NE(messageOf("net.setConditions({loss = 1})").find("a loss from 0 up to below 1"), std::string::npos);
    EXPECT_NE(messageOf("net.setConditions({delay = 1})").find("Unknown option \"delay\""), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerToolsTest, PlaysTheRecordingOfAPeerAgain) {
    fixture.runLua("client:send(server.localPlayer, 'Jump') server:send(client.localPlayer, 'Jumped', {channel = 'unreliable'})");
    step(2);
    // clang-format off
    fixture.runLua(R"(
        replay = net.newReplay(server:stopRecording())
        actor = replay:addPeer()
        replay:advance(replay.duration)
        events = actor:receive()
        sent = replay:receiveSent()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return actor.role .. ' ' .. actor.localPlayer .. ' ' .. tostring(replay.finished) .. ' ' .. tostring(replay.time == replay.duration)"), "server 1 true true");
    EXPECT_EQ(fixture.lua("return #events .. ' ' .. events[1].kind .. ' ' .. events[1].player .. ' ' .. events[2].kind .. ' ' .. events[2].data"), "2 joined 2 received Jump");
    EXPECT_EQ(fixture.lua("return #sent .. ' ' .. sent[1].player .. ' ' .. sent[1].channel .. ' ' .. sent[1].data"), "1 2 unreliable Jumped");

    EXPECT_NE(messageOf("net.newReplay('nothing')").find("badData: These bytes are no recording of a match"), std::string::npos);
    EXPECT_NE(messageOf("server:stopRecording()").find("This peer records nothing."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::net
