#include <gtest/gtest.h>

#include <chrono>
#include <map>
#include <string>
#include <thread>

#include "support/LuaFixture.hpp"

namespace haylen::lua::net {

class PeerTest : public ::testing::Test {
  protected:
    // An app that leaves out the QUIC of the engine, so its platform has no WebTransport client.
    static std::map<std::string, std::string> withoutQuic() {
        return {{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.net.quic"]}})"}};
    }

    // An app that leaves out the WebRTC of the engine, so its platform has no connections of it.
    static std::map<std::string, std::string> withoutWebRtc() {
        return {{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.net.webrtc"]}})"}};
    }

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

    // Runs a call that fails and answers the code and the message of its failure.
    static std::string failureOf(test::LuaFixture& fixture, const std::string& call) {
        return fixture.lua("local _, failure = pcall(function() " + call + " end) return failure.code .. ': ' .. failure.message");
    }
};

TEST_F(PeerTest, PlaysASessionOnALocalNetworkFromLua) {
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
    EXPECT_EQ(failureOf(fixture, "client:send(1, 'Hello.')"), "notOpen: The peer is closed.");
    fixture.runLua("server:send(2, 'Lost.') server:receive()");
    EXPECT_EQ(failureOf(fixture, "server:send(2, 'Hello.')"), "notFound: The player 1 does not reach the player 2.");
    EXPECT_NE(failureOf(fixture, "server:send(1, 'Hello.', {reliable = true})").find("invalid: Unknown option \"reliable\""), std::string::npos);
    EXPECT_EQ(failureOf(fixture, "require('haylen.net').newLocalNetwork({loss = 1})"), "invalid: A local network needs a loss from 0 up to below 1.");
    EXPECT_NE(fixture.lua("network:addPeer('server')").find("A local network holds one server at most."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The peers of a session go with the scene or the other owner that the session has, so nothing of a match goes on behind the menu that follows it.
TEST_F(PeerTest, ClosesThePeersOfASessionWithItsOwner) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local net = require('haylen.net')
        match = {}
        network = net.newLocalNetwork({owner = match})
        server, client = network:addPeer('server'), network:addPeer('client')
        listening = net.newWebSocketServer({host = '127.0.0.1', owner = match})
        listening:addPeer()
        port = listening.port
        network:advance(0.1)
        server:receive()
        match = nil
        collectgarbage()
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return port > 0 and listening.port"), "0");
    EXPECT_EQ(fixture.lua("local left = server:receive()[1] return left.kind .. ' ' .. left.player"), "left 2");
    EXPECT_EQ(failureOf(fixture, "server:send(2, 'Hello.')"), "notOpen: The owner of the peer ended, so the peer sends nothing more.");
    EXPECT_NE(fixture.lua("require('haylen.net').newUdpSession({role = 'server', owner = 'match'})").find("table"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerTest, PlaysASessionOverAWebSocketServerFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        server = net.newWebSocketServer({host = '127.0.0.1', maxMessageSize = 1024})
        host = server:addPeer()
        socket = net.connectWebSocket('ws://127.0.0.1:' .. server.port)
        client = socket:addPeer()
        heard = {host = {}, client = {}}
        function listenHost()
            for _, event in ipairs(host:receive()) do heard.host[#heard.host + 1] = event end
        end
        function listen()
            listenHost()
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
    ASSERT_TRUE(playUntil(fixture, "listenHost() or #heard.host == 3"));
    EXPECT_EQ(fixture.lua("return heard.host[3].kind .. ' ' .. heard.host[3].player"), "left 2");
    EXPECT_NE(fixture.lua("server:addPeer()").find("A WebSocket server holds one peer at a time, which it already has."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebSocketServer({port = 70000})").find("A WebSocket server listens on a port from 0 to 65535"), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebSocketServer({address = '::'})").find("Unknown option \"address\""), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerTest, PlaysASessionOverWebTransportFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        server = net.newWebTransportServer({host = '127.0.0.1', maxMessageSize = 1024, maxConnections = 4, certificate = 'development', keepAlive = 5, resumeWindow = 20})
        before = server.port .. ' ' .. #server.certificateHash
        heard = {host = {}, client = {}}
        function listenHost()
            for _, event in ipairs(host:receive()) do heard.host[#heard.host + 1] = event end
        end
        function listen()
            listenHost()
            for _, event in ipairs(client:receive()) do heard.client[#heard.client + 1] = event end
        end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return before"), "0 0");
    const std::string started = fixture.lua("local ok, failure = pcall(function() host = server:addPeer() end) return ok and 'listening' or failure.code .. ': ' .. failure.message");
    if (started.find("This platform has no QUIC") != std::string::npos) {
        GTEST_SKIP() << "This build has no QUIC, as the page of a browser has not, so it opens no WebTransport server.";
    }

    ASSERT_EQ(started, "listening");
    ASSERT_TRUE(playUntil(fixture, "server.port > 0"));
    EXPECT_EQ(fixture.lua("return #server.certificateHash .. ' ' .. #server:receive()"), "64 0");
    fixture.runLua("session = net.newWebTransportSession({url = 'https://127.0.0.1:' .. server.port .. '/match', serverCertificateHashes = {server.certificateHash}, reconnect = {initialDelay = 0.1}}) client = session:addPeer()");
    ASSERT_TRUE(playUntil(fixture, "listen() or (#heard.host == 1 and #heard.client == 1)"));
    EXPECT_EQ(fixture.lua("return heard.host[1].kind .. ' ' .. heard.host[1].player .. ' ' .. heard.client[1].kind .. ' ' .. heard.client[1].player"), "joined 2 joined 1");

    fixture.runLua("client:send(1, 'Move left.') host:send(2, 'State.', {channel = 'reliableUnordered'})");
    ASSERT_TRUE(playUntil(fixture, "listen() or (#heard.host == 2 and #heard.client == 2)"));
    EXPECT_EQ(fixture.lua("return heard.host[2].data .. ' ' .. heard.client[2].data .. ' ' .. heard.client[2].channel"), "Move left. State. reliableUnordered");

    fixture.runLua("client:close()");
    ASSERT_TRUE(playUntil(fixture, "listenHost() or #heard.host == 3"));
    EXPECT_EQ(fixture.lua("return heard.host[3].kind .. ' ' .. heard.host[3].player"), "left 2");
    EXPECT_NE(fixture.lua("server:addPeer()").find("A WebTransport server holds one peer at a time, which it already has."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebTransportServer({port = 70000})").find("A WebTransport server listens on a port from 0 to 65535"), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebTransportServer({certificate = 'development', keepAlive = 30})").find("The \"keepAlive\" of WebTransport is a time in seconds below 30"), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebTransportServer({address = '::'})").find("Unknown option \"address\""), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebTransportServer({})").find("A WebTransport server needs a certificate."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newWebTransportServer({certificate = 'self'})").find("unknown value 'self'"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The raw session reaches the server of a match, which hears its player and takes the first two streams that it opens, so the test finds the open session, its streams and its end.
TEST_F(PeerTest, OpensTheStreamsOfARawWebTransportSessionFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        server = net.newWebTransportServer({host = '127.0.0.1', certificate = 'development'})
        heard = {}
        function hear(name)
            return function(first, second) heard[#heard + 1] = name .. (second and ' ' .. first .. ' ' .. second or '') end
        end
    )");
    // clang-format on

    const std::string started = fixture.lua("local ok, failure = pcall(function() host = server:addPeer() end) return ok and 'listening' or failure.code .. ': ' .. failure.message");
    if (started.find("This platform has no QUIC") != std::string::npos) {
        GTEST_SKIP() << "This build has no QUIC, as the page of a browser has not, so it opens no WebTransport server.";
    }

    ASSERT_EQ(started, "listening");
    ASSERT_TRUE(playUntil(fixture, "server.port > 0"));
    // clang-format off
    fixture.runLua(R"(
        transport = net.connectWebTransport('https://127.0.0.1:' .. server.port .. '/match', {serverCertificateHashes = {server.certificateHash}})
        transport:on('connected', hear('connected'))
        transport:on('closed', hear('closed'))
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return transport.state"), "connecting");
    ASSERT_TRUE(playUntil(fixture, "transport.state == 'open'"));
    EXPECT_EQ(fixture.lua("return heard[1] .. ' ' .. tostring(transport.maxDatagramSize > 0)"), "connected true");

    fixture.runLua("answer = '' greeting = '\\2\\0{}' first = transport:openStream() second = transport:openStream() first:on('data', function(bytes) answer = answer .. bytes end) first:write(greeting .. greeting .. '\\5\\0Hello') transport:on('datagram', function(bytes) datagram = bytes end) third = transport:openStream() third:on('reset', hear('reset')) third:write('Hello.')");
    EXPECT_EQ(fixture.lua("return tostring(first.bidirectional) .. ' ' .. tostring(first.readable) .. ' ' .. tostring(first.writable) .. ' ' .. tostring(first.id < second.id)"), "true true true true");
    ASSERT_TRUE(playUntil(fixture, "heard[2] == 'reset'"));

    // The server reads one message on the stream, after its length and the byte of its channel, and answers it in the same form.
    fixture.runLua("messages = {} function listen() for _, event in ipairs(host:receive()) do messages[#messages + 1] = event end end");
    ASSERT_TRUE(playUntil(fixture, "listen() or #messages == 2"));
    EXPECT_EQ(fixture.lua("return messages[1].kind .. ' ' .. messages[2].data .. ' ' .. messages[2].channel"), "joined Hello reliableOrdered");
    fixture.runLua("host:send(messages[1].player, 'Welcome') host:send(messages[1].player, 'State', {channel = 'unreliable'})");
    ASSERT_TRUE(playUntil(fixture, "answer:sub(-9) == '\\7\\0Welcome' and datagram == '\\2State'"));
    EXPECT_EQ(fixture.lua(R"(return answer:match('"player":2,"returned":false,"server":1}'))"), R"("player":2,"returned":false,"server":1})");
    EXPECT_NE(fixture.lua("transport:openStream({bidirectional = false}):on('gone', print)").find("The WebTransport stream has no event \"gone\"."), std::string::npos);
    EXPECT_NE(fixture.lua("transport:sendDatagram(('a'):rep(70000))").find("Send it on a stream."), std::string::npos);

    fixture.runLua("transport:close(7, 'Left the match.')");
    ASSERT_TRUE(playUntil(fixture, "transport.state == 'closed'"));
    EXPECT_EQ(fixture.lua("return heard[3]"), "closed 7 Left the match.");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerTest, PlaysASessionOverUdpFromLua) {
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
TEST_F(PeerTest, JoinsAUdpSessionWithKeysAndATokenFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        serverKeys = net.sessionKeys()
        backend = net.tokenKeys()
        server = net.newUdpSession({role = 'server', host = '127.0.0.1', secretKey = serverKeys.secretKey, tokenKey = backend.publicKey, serverName = 'eu-1'})
        host = server:addPeer()
        token = net.connectToken(backend.secretKey, {server = 'eu-1', expiresIn = 60, data = 'Account 7.'})
        claims = net.verifyConnectToken(token, backend.publicKey)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return #serverKeys.secretKey .. ' ' .. #serverKeys.publicKey .. ' ' .. claims.server .. ' ' .. claims.data .. ' ' .. tostring(claims.expiresAt > os.time())"), "32 32 eu-1 Account 7. true");
    EXPECT_EQ(fixture.lua("return tostring(net.verifyConnectToken(token, net.tokenKeys().publicKey))"), "nil");
    ASSERT_TRUE(playUntil(fixture, "server.port > 0"));
    fixture.runLua("session = net.newUdpSession({host = '127.0.0.1', port = server.port, serverKey = serverKeys.publicKey, token = token}) client = session:addPeer()");
    ASSERT_TRUE(playUntil(fixture, "#host:receive() == 1"));
    EXPECT_EQ(fixture.lua("return server:tokenData(2)"), "Account 7.");

    fixture.runLua("refused = net.newUdpSession({host = '127.0.0.1', port = server.port, serverKey = serverKeys.publicKey}) guest = refused:addPeer()");
    ASSERT_TRUE(playUntil(fixture, "(function() host:receive() notice = refused:receive()[1] return notice ~= nil end)()"));
    EXPECT_EQ(fixture.lua("return notice.kind .. ' ' .. notice.code"), "failed tokenRequired");

    EXPECT_NE(fixture.lua("net.newUdpSession({role = 'server', secretKey = 'short'})").find("The key \"secretKey\" holds 32 bytes, and the string has 5."), std::string::npos);
    EXPECT_NE(fixture.lua("net.newUdpSession({role = 'server', tokenKey = backend.publicKey})").find("A server that checks connect tokens needs the name that its tokens name in \"serverName\""), std::string::npos);
    EXPECT_NE(fixture.lua("net.connectToken(backend.secretKey, {server = 'eu-1', expiresIn = 0})").find("A connect token needs a time to expire in \"expiresIn\" of more than 0 seconds and at most 100 years."), std::string::npos);
    EXPECT_NE(fixture.lua("net.connectToken(backend.secretKey, {expiresIn = 60})").find("A connect token names a server of 1 to 255 bytes, and the name has 0."), std::string::npos);
    EXPECT_NE(fixture.lua("net.connectToken(backend.secretKey, {server = 'eu-1', expiresIn = 60, audience = 'x'})").find("Unknown option \"audience\""), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The app carries the signals of two players between their sessions, as its server does, and the two then talk without it.
TEST_F(PeerTest, PlaysADirectSessionFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        stun = net.newUdpSession({role = 'server', host = '127.0.0.1'})
        stunPeer = stun:addPeer()
        sessions, peers, heard = {}, {}, {}
        function open(player)
            sessions[player] = net.newDirectSession({iceServers = {{urls = {'stun:127.0.0.1:' .. stun.port, 'turn:127.0.0.1:1'}, username = 'player', credential = 'secret'}}, maxMessageSize = 2048})
            peers[player] = sessions[player]:addPeer('member', player)
        end
        function play()
            for player, session in ipairs(sessions) do
                for _, event in ipairs(session:receive()) do
                    if event.kind == 'signal' then sessions[event.player]:signal(player, event.text) end
                end
                for _, event in ipairs(peers[player]:receive()) do heard[#heard + 1] = event.kind .. (event.data or '') end
            end
            return #heard
        end
    )");
    // clang-format on

    ASSERT_TRUE(playUntil(fixture, "stun.port > 0"));
    fixture.runLua("open(1) open(2) sessions[1]:connect(2)");
    ASSERT_TRUE(playUntil(fixture, "play() == 2"));
    fixture.runLua("peers[1]:send(2, 'Move left.')");
    ASSERT_TRUE(playUntil(fixture, "play() == 3"));
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ') .. ' ' .. peers[1]:maxMessageSize('unreliable')"), "joined joined receivedMove left. 2048");
    EXPECT_NE(fixture.lua("net.newDirectSession({iceServers = {{urls = {'https://example.com'}}}})").find("The address \"https://example.com\" names no STUN server."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerTest, RefusesAWebRtcSessionWhereThePlatformHasNoConnections) {
    test::LuaFixture fixture(withoutWebRtc());

    EXPECT_NE(failureOf(fixture, "require('haylen.net').newWebRtcSession({iceServers = {{urls = {'stun:stun.example.com'}}}})").find("unsupported: This platform has no WebRTC connections"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.net').newWebRtcSession({servers = {}})").find("Unknown option \"servers\""), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.net').newWebRtcSession({iceServers = {'stun:stun.example.com'}})").find("Every item of \"iceServers\" is a table"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerTest, RefusesAWebTransportSessionWhereThePlatformHasNoClient) {
    test::LuaFixture fixture(withoutQuic());

    EXPECT_NE(failureOf(fixture, "require('haylen.net').newWebTransportSession({url = 'https://server.example.com'})").find("unsupported: This platform has no WebTransport client"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.net').newWebTransportSession({address = 'https://server.example.com'})").find("Unknown option \"address\""), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerTest, RefusesARawWebTransportSessionFromLua) {
    test::LuaFixture fixture(withoutQuic());
    fixture.runLua("net = require('haylen.net')");

    EXPECT_NE(failureOf(fixture, "net.connectWebTransport('https://server.example.com', {headers = {authorization = 'Bearer token'}})").find("unsupported: This platform has no WebTransport client"), std::string::npos);
    EXPECT_NE(failureOf(fixture, "net.connectWebTransport('wss://server.example.com')").find("must start with \"https://\""), std::string::npos);
    EXPECT_NE(fixture.lua("net.connectWebTransport('https://server.example.com', {headers = {'authorization'}})").find("a string for the name and the value of each one"), std::string::npos);
    EXPECT_NE(fixture.lua("net.connectWebTransport('https://server.example.com', {header = {}})").find("Unknown option \"header\""), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(PeerTest, FallsBackToAWebSocketWhereThePlatformHasNoWebTransport) {
    test::LuaFixture fixture(withoutQuic());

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
