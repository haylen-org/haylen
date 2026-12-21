#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/SocketsClient.hpp"
#include "haylen/net/WebSocket.hpp"
#include "net/WebSocketFixture.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::net {

// Plugins of every language count the sockets of the app and hear their connections through `haylen.net.Sockets`.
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

    EchoServer server;
    test::EngineFixture fixture;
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

} // namespace haylen::net
