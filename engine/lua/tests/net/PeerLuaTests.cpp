#include <gtest/gtest.h>

#include <chrono>
#include <string>
#include <thread>

#include "support/LuaFixture.hpp"

namespace haylen::lua::net {

class PeerLuaTest : public ::testing::Test {
  protected:
    // Plays frames until the Lua condition answers true, as the frames of the engine carry the connections, and answers whether it did within the bound.
    static bool playUntil(test::LuaFixture& fixture, const std::string& condition) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (fixture.lua("return tostring(" + condition + ")") != "true") {
            if (std::chrono::steady_clock::now() >= deadline) {
                return false;
            }

            fixture.frames(1);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        return true;
    }
};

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

TEST_F(PeerLuaTest, PlaysASessionOverAWebSocketServerFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        server = net.newWebSocketServer({host = '127.0.0.1', maxMessageSize = 1024})
        host = server:addPeer()
        socket = net.connectWebSocket('ws://127.0.0.1:' .. server.port)
        client = socket:addPeer()
        heard = {host = {}, client = {}}
        function listen()
            for _, event in ipairs(host:receive()) do heard.host[#heard.host + 1] = event end
            for _, event in ipairs(client:receive()) do heard.client[#heard.client + 1] = event end
        end
    )");
    // clang-format on

    ASSERT_TRUE(playUntil(fixture, "listen() or (#heard.host == 1 and #heard.client == 1)"));
    EXPECT_EQ(fixture.lua("return heard.host[1].kind .. ' ' .. heard.host[1].player .. ' ' .. heard.client[1].kind .. ' ' .. heard.client[1].player"), "joined 2 joined 1");
    EXPECT_EQ(fixture.lua("return host.role .. ' ' .. host.localPlayer .. ' ' .. client.role .. ' ' .. client.localPlayer .. ' ' .. client:maxMessageSize('unreliable')"), "server 1 client 2 1024");

    fixture.runLua("client:send(1, 'Move left.') host:send(2, 'State.', {channel = 'unreliable'})");
    ASSERT_TRUE(playUntil(fixture, "listen() or (#heard.host == 2 and #heard.client == 2)"));
    EXPECT_EQ(fixture.lua("return heard.host[2].data .. ' ' .. heard.client[2].data .. ' ' .. heard.client[2].channel"), "Move left. State. unreliable");
    EXPECT_EQ(fixture.lua("return client:stats(1).sentBytes .. ' ' .. host:stats(2).receivedBytes"), "10 10");

    fixture.runLua("client:close()");
    ASSERT_TRUE(playUntil(fixture, "listen() or #heard.host == 3"));
    EXPECT_EQ(fixture.lua("return heard.host[3].kind .. ' ' .. heard.host[3].player"), "left 2");
    EXPECT_NE(fixture.lua("server:addPeer()").find("A WebSocket server holds one peer at a time, which it already has."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebSocketServer({port = 70000})").find("A WebSocket server listens on a port from 0 to 65535"), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebSocketServer({address = '::'})").find("Unknown option \"address\""), std::string::npos);
    EXPECT_NE(fixture.lua("net.connectWebSocket('ws://127.0.0.1:1', {reconnect = true}):addPeer()").find("A WebSocket that reconnects carries no peer"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerLuaTest, PlaysASessionOverWebTransportFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        server = net.newWebTransportServer({host = '127.0.0.1', maxMessageSize = 1024, maxConnections = 4, certificate = 'development'})
        before = server.port .. ' ' .. #server.certificateHash
        heard = {host = {}, client = {}}
        function listen()
            for _, event in ipairs(host:receive()) do heard.host[#heard.host + 1] = event end
            for _, event in ipairs(client:receive()) do heard.client[#heard.client + 1] = event end
        end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return before"), "0 0");
    const std::string started = fixture.lua("local ok, failure = pcall(function() host = server:addPeer() end) return ok and 'listening' or failure");
    if (started.find("This platform has no QUIC") != std::string::npos) {
        GTEST_SKIP() << "This build has no QUIC, as the page of a browser has not, so it opens no WebTransport server.";
    }

    ASSERT_EQ(started, "listening");
    ASSERT_TRUE(playUntil(fixture, "server.port > 0"));
    EXPECT_EQ(fixture.lua("return #server.certificateHash .. ' ' .. #server:receive()"), "64 0");
    fixture.runLua("session = net.newWebTransportSession({url = 'https://127.0.0.1:' .. server.port .. '/match', serverCertificateHashes = {server.certificateHash}}) client = session:addPeer(2)");
    ASSERT_TRUE(playUntil(fixture, "listen() or (#heard.host == 1 and #heard.client == 1)"));
    EXPECT_EQ(fixture.lua("return heard.host[1].kind .. ' ' .. heard.host[1].player .. ' ' .. heard.client[1].kind .. ' ' .. heard.client[1].player"), "joined 2 joined 1");

    fixture.runLua("client:send(1, 'Move left.') host:send(2, 'State.', {channel = 'reliableUnordered'})");
    ASSERT_TRUE(playUntil(fixture, "listen() or (#heard.host == 2 and #heard.client == 2)"));
    EXPECT_EQ(fixture.lua("return heard.host[2].data .. ' ' .. heard.client[2].data .. ' ' .. heard.client[2].channel"), "Move left. State. reliableUnordered");

    fixture.runLua("client:close()");
    ASSERT_TRUE(playUntil(fixture, "listen() or #heard.host == 3"));
    EXPECT_EQ(fixture.lua("return heard.host[3].kind .. ' ' .. heard.host[3].player"), "left 2");
    EXPECT_NE(fixture.lua("server:addPeer()").find("A WebTransport server holds one peer at a time, which it already has."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebTransportServer({port = 70000})").find("A WebTransport server listens on a port from 0 to 65535"), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebTransportServer({address = '::'})").find("Unknown option \"address\""), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebTransportServer({})").find("A WebTransport server needs a certificate."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebTransportServer({certificate = 'self'})").find("unknown value 'self'"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerLuaTest, PlaysASessionOverUdpFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        server = net.newUdpSession({role = 'server', host = '127.0.0.1', maxMessageSize = 2048})
        host = server:addPeer()
        heard = {host = {}, client = {}}
        function listen()
            for _, event in ipairs(host:receive()) do heard.host[#heard.host + 1] = event end
            if client then
                for _, event in ipairs(client:receive()) do heard.client[#heard.client + 1] = event end
            end
        end
    )");
    // clang-format on

    ASSERT_TRUE(playUntil(fixture, "server.port > 0"));
    fixture.runLua("session = net.newUdpSession({host = '127.0.0.1', port = server.port, timeout = 5}) client = session:addPeer()");
    ASSERT_TRUE(playUntil(fixture, "listen() or (#heard.host == 1 and #heard.client == 1)"));
    EXPECT_EQ(fixture.lua("return heard.host[1].kind .. ' ' .. heard.host[1].player .. ' ' .. heard.client[1].kind .. ' ' .. heard.client[1].player"), "joined 2 joined 1");
    EXPECT_EQ(fixture.lua("return host.role .. ' ' .. client.role .. ' ' .. client.localPlayer .. ' ' .. client:maxMessageSize('reliableOrdered') .. ' ' .. client:maxMessageSize('unreliable')"), "server client 2 2048 2048");

    fixture.runLua("client:send(1, 'Move left.') host:send(2, 'State.', {channel = 'unreliable'})");
    ASSERT_TRUE(playUntil(fixture, "listen() or (#heard.host == 2 and #heard.client == 2)"));
    EXPECT_EQ(fixture.lua("return heard.host[2].data .. ' ' .. heard.client[2].data .. ' ' .. heard.client[2].channel"), "Move left. State. unreliable");

    fixture.runLua("host:disconnect(2)");
    ASSERT_TRUE(playUntil(fixture, "listen() or #heard.client == 3"));
    EXPECT_EQ(fixture.lua("return heard.client[3].kind .. ' ' .. session:receive()[1].kind"), "left closed");
    EXPECT_NE(fixture.lua("server:addPeer()").find("A UDP session holds one peer at a time, which it already has."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newUdpSession({port = 7777})").find("A client of a UDP session needs the address of its server in \"host\"."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newUdpSession({role = 'member'})").find("A UDP session takes the role \"server\" or \"client\"."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newUdpSession({role = 'server', address = '::'})").find("Unknown option \"address\""), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A server with a static key and the key of its backend takes a client that knows its key and brings a token of the backend, and hands the app the data of the token.
TEST_F(PeerLuaTest, JoinsAUdpSessionWithKeysAndATokenFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        serverKeys = net.sessionKeys()
        backend = net.tokenKeys()
        server = net.newUdpSession({role = 'server', host = '127.0.0.1', secretKey = serverKeys.secretKey, tokenKey = backend.publicKey, serverName = 'eu-1'})
        host = server:addPeer()
        token = net.connectToken({server = 'eu-1', expiresIn = 60, data = 'Account 7.'}, backend.secretKey)
        claims = net.verifyConnectToken(token, backend.publicKey)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return #serverKeys.secretKey .. ' ' .. #serverKeys.publicKey .. ' ' .. claims.server .. ' ' .. claims.data .. ' ' .. tostring(claims.expiresAt > os.time())"), "32 32 eu-1 Account 7. true");
    EXPECT_EQ(fixture.lua("return tostring(net.verifyConnectToken(token, net.tokenKeys().publicKey))"), "nil");
    ASSERT_TRUE(playUntil(fixture, "server.port > 0"));
    fixture.runLua("session = net.newUdpSession({host = '127.0.0.1', port = server.port, serverKey = serverKeys.publicKey, token = token}) client = session:addPeer()");
    ASSERT_TRUE(playUntil(fixture, "#host:receive() == 1"));
    EXPECT_EQ(fixture.lua("return server:tokenData(2)"), "Account 7.");

    EXPECT_NE(fixture.lua("net.newUdpSession({role = 'server', secretKey = 'short'})").find("The key \"secretKey\" holds 32 bytes, and the string has 5."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newUdpSession({role = 'server', tokenKey = backend.publicKey})").find("A server that checks connect tokens needs the name that its tokens name in \"serverName\""), std::string::npos);
    EXPECT_NE(fixture.lua("net.connectToken({server = 'eu-1', expiresIn = 0}, backend.secretKey)").find("A connect token needs a time to expire in \"expiresIn\" of more than 0 seconds."), std::string::npos);
    EXPECT_NE(fixture.lua("net.connectToken({expiresIn = 60}, backend.secretKey)").find("A connect token names a server of 1 to 255 bytes, and the name has 0."), std::string::npos);
    EXPECT_NE(fixture.lua("net.connectToken({server = 'eu-1', expiresIn = 60, audience = 'x'}, backend.secretKey)").find("Unknown option \"audience\""), std::string::npos);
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

TEST_F(PeerLuaTest, FallsBackToAWebSocketWhereThePlatformHasNoWebTransport) {
    test::LuaFixture fixture;

    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local session = require('haylen.net').newWebTransportSession({url = 'https://server.example.com', fallbackUrl = 'ws://127.0.0.1:1'})
        local notices = session:receive()
        return notices[1].kind .. ' ' .. #notices
    )"), "fallback 1");
    // clang-format on
    EXPECT_NE(fixture.lua("require('haylen.net').newWebTransportSession({url = 'https://server.example.com', fallbackUrl = 'https://server.example.com'})").find("must start with \"ws://\" or \"wss://\""), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::net
