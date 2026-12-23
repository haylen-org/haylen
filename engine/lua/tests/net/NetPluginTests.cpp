#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/Socket.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "haylen/net/WebSocket.hpp"
#include "net/WebSocketFixture.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::net {

class NetPluginTest : public haylen::net::WebSocketFixture {
  protected:
    // Echoes what a TCP client sends until the client ends its side, then hangs up.
    static void echo(test::LoopbackPeer& peer) {
        while (const std::optional<std::string> bytes = peer.read()) {
            if (!peer.write(*bytes)) {
                return;
            }
        }
    }

    [[nodiscard]] static std::span<const std::uint8_t> bytesOf(std::string_view text) {
        return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }
};

TEST_F(NetPluginTest, PumpsSocketsWithoutAllocating) {
    const EchoServer server;
    test::LuaFixture fixture;
    haylen::net::NetPlugin& plugin = fixture.engine().getService<haylen::net::NetPlugin>();
    const std::shared_ptr<haylen::net::WebSocket> socket = plugin.connectWebSocket(server.getUrl());
    ASSERT_TRUE(fixture.frameUntil([&] { return socket->getState() == haylen::net::WebSocket::State::Open; }));
    plugin.beginFrame(fixture.engine(), {});

    const test::AllocationTracker tracker;
    plugin.beginFrame(fixture.engine(), {});
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(NetPluginTest, ClosesOpenSocketsWhenTheAppStops) {
    const EchoServer server;
    std::shared_ptr<haylen::net::WebSocket> socket;
    {
        test::LuaFixture fixture;
        socket = fixture.engine().getService<haylen::net::NetPlugin>().connectWebSocket(server.getUrl());
        EXPECT_EQ(fixture.engine().getService<haylen::net::NetPlugin>().getOpenSocketCount(), 1U);
        ASSERT_TRUE(fixture.frameUntil([&] { return socket->getState() == haylen::net::WebSocket::State::Open; }));
        socket->opened.connect([] {});
    }
    EXPECT_TRUE(socket->opened.empty());
    EXPECT_EQ(socket->getState(), haylen::net::WebSocket::State::Closing);

    // The socket that the app still holds let go of its connection with the job system of the engine, so it reports nothing and goes without touching it.
    int calls = 0;
    socket->received.connect([&calls](std::string_view, bool) { ++calls; });
    socket->failed.connect([&calls](const haylen::net::Failure&) { ++calls; });
    socket->disconnected.connect([&calls](int, std::string_view) { ++calls; });
    socket->closed.connect([&calls](int, std::string_view) { ++calls; });
    EXPECT_FALSE(socket->pump());
    EXPECT_EQ(calls, 0);
    EXPECT_EQ(socket->getState(), haylen::net::WebSocket::State::Closing);
    socket.reset();
}

TEST_F(NetPluginTest, PublishesConnectionEvents) {
    const EchoServer server;
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local net = require('haylen.net')
        local events = require('haylen.events')
        log = {}
        events.on('webSocketConnected', function(data) log[#log + 1] = 'connected ' .. tostring(data.url == url) end)
        events.on('webSocketDisconnected', function(data) log[#log + 1] = 'disconnected ' .. data.code .. ' ' .. data.reason end)
        events.on('webSocketReconnecting', function(data) log[#log + 1] = 'reconnecting ' .. data.attempt .. ' ' .. tostring(data.delay <= 0.01) end)
        url = ')" + server.getUrl() + R"('
        socket = net.connectWebSocket(url, {reconnect = {initialDelay = 0.01, maxDelay = 0.05, multiplier = 3, jitter = 0, maxAttempts = 4}})
        socket:on('connected', function() if socket.attempt == 0 and not said then said = true socket:send('bye') end end)
        socket:on('reconnecting', function(attempt, delay) log[#log + 1] = 'socket reconnecting ' .. attempt end)
        socket:on('disconnected', function(code) log[#log + 1] = 'socket disconnect ' .. code end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #log") == "6"; }));
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "connected true, disconnected 4001 server bye, socket disconnect 4001, reconnecting 1 true, socket reconnecting 1, connected true");
    EXPECT_EQ(fixture.lua("return socket.state .. ' ' .. socket.attempt"), "open 0");

    // A socket gives up after its attempts, and `true` picks the default backoff.
    fixture.runLua("failing = require('haylen.net').connectWebSocket('" + refusedUrl() + "', {reconnect = {initialDelay = 0, maxAttempts = 2}}) failing:on('closed', function(code) gaveUp = code end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(gaveUp)") == "1006"; }));
    EXPECT_EQ(fixture.lua("return require('haylen.net').connectWebSocket('" + server.getUrl() + "', {reconnect = true}).state"), "connecting");
    EXPECT_NE(fixture.lua("require('haylen.net').connectWebSocket('" + server.getUrl() + "', {reconnect = {delay = 1}})").find("Unknown option \"delay\""), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.net').connectWebSocket('" + server.getUrl() + "', {reconnect = {jitter = 3}})").find("jitter between 0 and 1"), std::string::npos);
}

// The plugin delivers the bytes of a TCP socket in the frames of the engine and lets go of the socket once it closed, and when the app stops it lets go of a socket that the app still holds, which reports nothing after.
TEST_F(NetPluginTest, DeliversTcpSocketsInTheFramesAndLetsGoOfThemWhenTheAppStops) {
    const test::LoopbackServer server(&NetPluginTest::echo);
    std::shared_ptr<haylen::net::Socket> held;
    {
        test::LuaFixture fixture;
        haylen::net::NetPlugin& plugin = fixture.engine().getService<haylen::net::NetPlugin>();
        const std::shared_ptr<haylen::net::Socket> finished = plugin.connectSocket("127.0.0.1", server.getPort());
        held = plugin.connectSocket("127.0.0.1", server.getPort());
        EXPECT_EQ(plugin.getOpenSocketCount(), 2U);

        std::string received;
        finished->received.connect([&received](std::span<const std::uint8_t> bytes) { received.append(bytes.begin(), bytes.end()); });
        ASSERT_TRUE(fixture.frameUntil([&] { return finished->getState() == haylen::net::Socket::State::Open; }));
        finished->send(bytesOf("score 42"));
        ASSERT_TRUE(fixture.frameUntil([&] { return received == "score 42"; }));

        finished->shutdownSend();
        ASSERT_TRUE(fixture.frameUntil([&] { return plugin.getOpenSocketCount() == 1U; }));
        EXPECT_EQ(finished->getState(), haylen::net::Socket::State::Closed);
        ASSERT_TRUE(fixture.frameUntil([&] { return held->getState() == haylen::net::Socket::State::Open; }));
    }

    int calls = 0;
    held->received.connect([&calls](std::span<const std::uint8_t>) { ++calls; });
    held->closed.connect([&calls] { ++calls; });
    EXPECT_FALSE(held->pump());
    EXPECT_EQ(calls, 0);
}

// The plugin delivers the datagrams of a UDP socket in the frames of the engine, and when the app stops it lets go of a socket that the app still holds, which reports nothing after.
TEST_F(NetPluginTest, DeliversUdpSocketsInTheFramesAndLetsGoOfThemWhenTheAppStops) {
    std::shared_ptr<haylen::net::UdpSocket> held;
    {
        test::LuaFixture fixture;
        haylen::net::NetPlugin& plugin = fixture.engine().getService<haylen::net::NetPlugin>();
        const std::shared_ptr<haylen::net::UdpSocket> sender = plugin.openUdpSocket({.host = "127.0.0.1"});
        held = plugin.openUdpSocket({.host = "127.0.0.1"});

        std::string received;
        // clang-format off
        held->received.connect([&received](std::span<const std::uint8_t> bytes, std::string_view, int) {
            received.append(bytes.begin(), bytes.end());
        });
        // clang-format on
        ASSERT_TRUE(fixture.frameUntil([&] { return sender->getState() == haylen::net::UdpSocket::State::Open && held->getState() == haylen::net::UdpSocket::State::Open; }));
        sender->send("127.0.0.1", held->getPort(), bytesOf("score 42"));
        ASSERT_TRUE(fixture.frameUntil([&] { return received == "score 42"; }));

        sender->close();
        ASSERT_TRUE(fixture.frameUntil([&] { return sender->getState() == haylen::net::UdpSocket::State::Closed; }));
    }

    int calls = 0;
    held->received.connect([&calls](std::span<const std::uint8_t>, std::string_view, int) { ++calls; });
    held->closed.connect([&calls] { ++calls; });
    EXPECT_EQ(held->getState(), haylen::net::UdpSocket::State::Closed);
    EXPECT_FALSE(held->pump());
    EXPECT_EQ(calls, 0);
}

} // namespace haylen::lua::net
