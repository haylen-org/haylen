#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::net {

class PeerLuaTest : public ::testing::Test {};

TEST_F(PeerLuaTest, PlaysASessionOnALocalNetworkFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local net = require('haylen.net')
        network = net.newLocalNetwork({latency = 0.05, seed = 3})
        server = network:addPeer('server')
        client = network:addPeer('client')
        network:advance(0.05)
        joined = server:receive()[1]
        client:receive()
        client:send(server.localPlayer, 'Move left.')
        client:send(server.localPlayer, 'State.', {channel = 'unreliable'})
        network:advance(0.05)
        messages = server:receive()
        stats = client:stats(server.localPlayer)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return server.role .. ' ' .. client.role .. ' ' .. server.localPlayer .. ' ' .. client.localPlayer"), "server client 1 2");
    EXPECT_EQ(fixture.lua("return joined.kind .. ' ' .. joined.player .. ' ' .. tostring(joined.data)"), "joined 2 nil");
    EXPECT_EQ(fixture.lua("return #messages .. ' ' .. messages[1].data .. ' ' .. messages[1].channel .. ' ' .. messages[2].channel"), "2 Move left. reliableOrdered unreliable");
    EXPECT_EQ(fixture.lua("return stats.sentBytes .. ' ' .. stats.roundTrip .. ' ' .. network.time"), "16 0.1 0.1");
    EXPECT_EQ(fixture.lua("return client:maxMessageSize('unreliable')"), "1200");

    fixture.runLua("client:close() client:close() network:advance(0.05) left = server:receive()[1]");
    EXPECT_EQ(fixture.lua("return left.kind .. ' ' .. left.player"), "left 2");
    EXPECT_NE(fixture.lua("client:send(1, 'Hello.')").find("The peer is closed."), std::string::npos);
    EXPECT_NE(fixture.lua("server:send(2, 'Hello.')").find("The player 1 does not reach the player 2."), std::string::npos);
    EXPECT_NE(fixture.lua("server:send(1, 'Hello.', {reliable = true})").find("Unknown option \"reliable\""), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.net').newLocalNetwork({loss = 1})").find("A local network needs a loss from 0 up to below 1."), std::string::npos);
    EXPECT_NE(fixture.lua("network:addPeer('server')").find("A local network holds one server at most."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerLuaTest, RefusesAWebRtcSessionWhereThePlatformHasNoConnections) {
    test::LuaFixture fixture;

    EXPECT_NE(fixture.lua("require('haylen.net').newWebRtcSession({iceServers = {{urls = {'stun:stun.example.com'}}}})").find("This platform has no WebRTC connections"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.net').newWebRtcSession({servers = {}})").find("Unknown option \"servers\""), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.net').newWebRtcSession({iceServers = {'stun:stun.example.com'}})").find("Every item of \"iceServers\" is a table"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerLuaTest, RefusesAWebTransportSessionWhereThePlatformHasNoClient) {
    test::LuaFixture fixture;

    EXPECT_NE(fixture.lua("require('haylen.net').newWebTransportSession({url = 'https://server.example.com', serverPlayer = 1})").find("This platform has no WebTransport client"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.net').newWebTransportSession({address = 'https://server.example.com'})").find("Unknown option \"address\""), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::net
