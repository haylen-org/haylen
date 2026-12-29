#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "CourierPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/SocketClient.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/net/UdpSocketClient.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/net/WebSocketClient.hpp"
#include "net/WebSocketFixture.hpp"
#include "support/ContractFailure.hpp"
#include "support/EngineFixture.hpp"
#include "support/LoopbackPeer.hpp"
#include "support/LoopbackServer.hpp"

namespace haylen::net {

// Plugins of every language open sockets of their own, count those of the app and hear their connections through `haylen.net.Sockets`.
class SocketsServiceTest : public WebSocketFixture {
  protected:
    // Listens to the events of a type under the owner, writing what each one says into `heard`.
    void listen(std::string_view name, HaylenOwner owner, std::function<std::string(const void*)> describe) {
        const std::uint32_t type = fixture.engine().getClient<core::TypesClient>().find(name);
        // clang-format off
        fixture.engine().getClient<core::EventsClient>().listen(type, core::ContractCallback::make<core::EventsClient::Delivery>([this, describe](const core::EventsClient::Delivery& delivery) {
            heard.push_back(describe(delivery.event.pointer));
        }), {.owner = owner, .priority = 0, .channel = "", .next = nullptr});
        // clang-format on
    }

    [[nodiscard]] static std::span<const std::byte> bytesOf(std::string_view text) {
        return std::as_bytes(std::span(text));
    }

    [[nodiscard]] static std::string textOf(std::span<const std::byte> bytes) {
        return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }

    EchoServer server;
    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-courier", .entry = &haylen_plugin_c_courier}}}};
    std::vector<std::string> heard;
};

TEST_F(SocketsServiceTest, CountsTheSocketsAndPublishesTheirConnections) {
    fixture.frames(1);
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto sockets = fixture.engine().getClient<SocketsClient>();
    const HaylenOwner owner = lifetimes.create({});
    // clang-format off
    listen(SocketsClient::WebSocketConnected::kName, owner, [](const void* pointer) {
        const auto event = SocketsClient::WebSocketConnected::fromC(*static_cast<const HaylenNetSocketsWebSocketConnected*>(pointer));
        return "connected " + std::string(event.protocol);
    });
    listen(SocketsClient::WebSocketDisconnected::kName, owner, [](const void* pointer) {
        const auto event = SocketsClient::WebSocketDisconnected::fromC(*static_cast<const HaylenNetSocketsWebSocketDisconnected*>(pointer));
        return "disconnected " + std::to_string(event.code) + " " + std::string(event.reason);
    });
    // clang-format on
    EXPECT_EQ(sockets.getOpenSocketCount(), 0U);

    WebSocket::Options options;
    options.protocols = {"chat"};
    const std::shared_ptr<WebSocket> socket = fixture.engine().getService<NetPlugin>().connectWebSocket(server.getUrl(), std::move(options));
    EXPECT_EQ(sockets.getOpenSocketCount(), 1U);
    ASSERT_TRUE(fixture.frameUntil([&socket] { return socket->getState() == WebSocket::State::Open; }));
    socket->send("bye");
    ASSERT_TRUE(fixture.frameUntil([&sockets] { return sockets.getOpenSocketCount() == 0; }));

    lifetimes.end(owner);
    EXPECT_EQ(heard, (std::vector<std::string>{"connected chat", "disconnected 4001 server bye"}));
}

// The courier releases its connection inside its own callback, which the engine lets go only once the callback returned.
TEST_F(SocketsServiceTest, APluginOfCPassesBytesOverTcp) {
    // clang-format off
    test::LoopbackServer echo([](test::LoopbackPeer& peer) {
        while (const std::optional<std::string> bytes = peer.read()) {
            static_cast<void>(peer.write(*bytes));
        }
    });
    // clang-format on
    fixture.frames(1);
    const HaylenObject object = fixture.engine().findObject(core::Names::intern(TEST_COURIER_SERVICE));
    const auto& courier = *static_cast<const TestCourierTable*>(object.table);
    ASSERT_EQ(courier.carry(object.self, static_cast<std::uint32_t>(echo.getPort()), nullptr), HAYLEN_RESULT_OK);
    ASSERT_TRUE(fixture.frameUntil([&] { return courier.isDone(object.self); }));
    EXPECT_EQ(core::ContractValues::fromC(courier.getAnswer(object.self)), "A letter of C.");
    EXPECT_TRUE(fixture.frameUntil([this] { return fixture.engine().getClient<SocketsClient>().getOpenSocketCount() == 0; }));
}

TEST_F(SocketsServiceTest, APluginPassesMessagesOverAWebSocket) {
    fixture.frames(1);
    const auto sockets = fixture.engine().getClient<SocketsClient>();
    using Kind = WebSocketClient::EventKind;
    // clang-format off
    const HaylenCallback events = core::ContractCallback::make<WebSocketClient::Event>([this](const WebSocketClient::Event& event) {
        const std::string name(core::EnumNames<Kind>::name(event.kind));
        const std::string message(core::EnumNames<WebSocketClient::MessageKind>::name(event.messageKind));
        heard.push_back(event.kind == Kind::Received ? message + " " + textOf(event.data) : name + " " + (event.data.empty() ? std::string(event.kind == Kind::Opened ? event.protocol : event.message) : textOf(event.data)));
    });
    // clang-format on
    const std::vector<HaylenString> protocols{core::ContractValues::toC("chat")};
    const WebSocketClient socket = sockets.connectWebSocket(server.getUrl(), {.protocols = protocols}, events);
    EXPECT_EQ(socket.getState(), WebSocketClient::State::Connecting);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.send(bytesOf("early"), WebSocketClient::MessageKind::Text); }), "notOpen");
    ASSERT_TRUE(fixture.frameUntil([&socket] { return socket.getState() == WebSocketClient::State::Open; }));

    socket.send(bytesOf("hello"), WebSocketClient::MessageKind::Text);
    socket.send(bytesOf("raw"), WebSocketClient::MessageKind::Binary);
    socket.ping(bytesOf("beat"));
    EXPECT_LT(socket.getRoundTrip(), 0.0);
    ASSERT_TRUE(fixture.frameUntil([this] { return heard.size() == 4; }));
    EXPECT_GE(socket.getRoundTrip(), 0.0);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.close(1001, ""); }), "invalid");
    socket.close(0, "");
    ASSERT_TRUE(fixture.frameUntil([&socket] { return socket.getState() == WebSocketClient::State::Closed; }));
    EXPECT_EQ(heard, (std::vector<std::string>{"opened chat", "text hello", "binary raw", "ponged beat", "disconnected ", "closed "}));
    socket.release();
}

// A socket that its plugin released goes on closing without the plugin hearing it.
TEST_F(SocketsServiceTest, AReleasedWebSocketReportsNothingMore) {
    fixture.frames(1);
    const auto sockets = fixture.engine().getClient<SocketsClient>();
    const WebSocketClient socket = sockets.connectWebSocket(server.getUrl(), {}, core::ContractCallback::make<WebSocketClient::Event>([this](const WebSocketClient::Event&) { heard.emplace_back("event"); }));
    ASSERT_TRUE(fixture.frameUntil([&socket] { return socket.getState() == WebSocketClient::State::Open; }));
    heard.clear();
    socket.release();
    ASSERT_TRUE(fixture.frameUntil([&sockets] { return sockets.getOpenSocketCount() == 0; }));
    EXPECT_TRUE(heard.empty());
}

TEST_F(SocketsServiceTest, APluginPassesDatagramsBetweenTwoSockets) {
    fixture.frames(1);
    const auto sockets = fixture.engine().getClient<SocketsClient>();
    std::uint32_t senderPort = 0;
    // clang-format off
    const UdpSocketClient receiver = sockets.openUdpSocket({.host = "127.0.0.1"}, core::ContractCallback::make<UdpSocketClient::Event>([&](const UdpSocketClient::Event& event) {
        if (event.kind == UdpSocketClient::EventKind::Received) {
            heard.push_back(std::string(event.host) + " " + textOf(event.data));
            senderPort = event.port;
        }
    }));
    // clang-format on
    const UdpSocketClient sender = sockets.openUdpSocket({.host = "127.0.0.1"}, core::ContractCallback::make<UdpSocketClient::Event>([](const UdpSocketClient::Event&) {}));
    ASSERT_TRUE(fixture.frameUntil([&] { return receiver.getPort() != 0 && sender.getPort() != 0; }));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { sender.send("127.0.0.1", 0, bytesOf("nowhere")); }), "invalid");

    // The system may drop a datagram even on one machine, so the sender repeats it until one arrived.
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([&] {
        sender.send("127.0.0.1", receiver.getPort(), bytesOf("wave"));
        return !heard.empty();
    }));
    // clang-format on
    EXPECT_EQ(heard.front(), "127.0.0.1 wave");
    EXPECT_EQ(senderPort, sender.getPort());
    sender.release();
    receiver.release();
}

// What a plugin asks wrongly fails at once and lets its callback go, while a server that does not answer is news of the connection.
TEST_F(SocketsServiceTest, RefusesWhatItCannotOpenAndReportsAServerThatDoesNotAnswer) {
    fixture.frames(1);
    const auto sockets = fixture.engine().getClient<SocketsClient>();
    const auto witness = std::make_shared<int>(0);
    // clang-format off
    EXPECT_EQ(test::ContractFailure::codeOf([&] {
        static_cast<void>(sockets.connectWebSocket("https://example.com", {}, core::ContractCallback::make<WebSocketClient::Event>([witness](const WebSocketClient::Event&) {})));
    }), "invalid");
    EXPECT_EQ(test::ContractFailure::codeOf([&] {
        static_cast<void>(sockets.connectSocket("127.0.0.1", 70000, {}, core::ContractCallback::make<SocketClient::Event>([witness](const SocketClient::Event&) {})));
    }), "invalid");
    EXPECT_EQ(test::ContractFailure::codeOf([&] {
        static_cast<void>(sockets.connectSocket("127.0.0.1", 80, {.security = static_cast<SocketClient::Security>(9)}, core::ContractCallback::make<SocketClient::Event>([witness](const SocketClient::Event&) {})));
    }), "invalid");
    EXPECT_EQ(witness.use_count(), 1);

    const auto port = static_cast<std::uint32_t>(test::LoopbackServer::findRefusedPort());
    const SocketClient socket = sockets.connectSocket("127.0.0.1", port, {}, core::ContractCallback::make<SocketClient::Event>([this](const SocketClient::Event& event) {
        heard.emplace_back(core::EnumNames<SocketClient::EventKind>::name(event.kind));
    }));
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&socket] { return socket.getState() == SocketClient::State::Closed; }));
    EXPECT_EQ(heard, (std::vector<std::string>{"failed", "closed"}));
    socket.release();
}

} // namespace haylen::net
