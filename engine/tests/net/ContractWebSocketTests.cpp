#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/platform/WebSocketConnectionProvider.hpp"
#include "haylen/platform/WebSocketsProvider.hpp"
#include "support/ContractFailure.hpp"

namespace haylen::net {

// Connects WebSockets through a service `haylen.platform.WebSockets` that the test drives, as the page of a browser carries them on the web.
class ContractWebSocketTest : public ::testing::Test {
  protected:
    // One connection of the service, which records what the socket asked of it and reports the events that the test sends.
    class Connection final : public platform::WebSocketConnectionProvider {
      public:
        Connection(HaylenCallback events, int& released) : listener(events), releases(released) {}

        void send(std::span<const std::byte> data, platform::WebSocketConnectionClient::MessageKind kind) override {
            sent.emplace_back(std::string(reinterpret_cast<const char*>(data.data()), data.size()), kind == platform::WebSocketConnectionClient::MessageKind::Binary);
        }

        void close(std::int32_t code, std::string_view reason) noexcept override {
            closedWith = code;
            closeReason = reason;
        }

        [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
            return buffered;
        }

        void release() noexcept override {
            ++releases;
            delete this;
        }

        void report(const platform::WebSocketsClient::Event& event) const {
            listener.invoke(platform::WebSocketsClient::Event::toC(event).header);
        }

        std::vector<std::pair<std::string, bool>> sent;
        std::int32_t closedWith = 0;
        std::string closeReason;
        std::uint64_t buffered = 0;

      private:
        core::ContractCallback listener;
        int& releases;
    };

    // Opens connections, or refuses every address with the reason of a browser while `refusal` holds one.
    class Service final : public platform::WebSocketsProvider {
      public:
        [[nodiscard]] platform::WebSocketConnectionClient open(std::string_view url, std::span<const HaylenString> protocols, HaylenCallback events) override {
            if (!refusal.empty()) {
                core::ContractCallback discarded(events);
                throw core::ContractError(HAYLEN_RESULT_FAILED, refusal);
            }

            address = url;
            for (const HaylenString& protocol : protocols) {
                offered.emplace_back(core::ContractValues::fromC(protocol));
            }

            connection = new Connection(events, released);
            return connection->getClient();
        }

        Connection* connection = nullptr;
        std::string address;
        std::vector<std::string> offered;
        std::string refusal;
        int released = 0;
    };

    [[nodiscard]] WebSocket::Options withService() {
        return {.protocols = {"chat"}, .platformWebSockets = service.getClient()};
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    Service service;
};

TEST_F(ContractWebSocketTest, ExchangesMessagesThroughTheServiceAndReleasesItsConnectionOnce) {
    WebSocket socket(jobs, "wss://example.com/live", withService());
    ASSERT_NE(service.connection, nullptr);
    EXPECT_EQ(service.address, "wss://example.com/live");
    EXPECT_EQ(service.offered, std::vector<std::string>{"chat"});

    std::vector<std::pair<std::string, bool>> received;
    std::string protocol;
    std::vector<int> closedWith;
    socket.opened.connect([&] { protocol = socket.getProtocol(); });
    socket.received.connect([&](std::string_view data, bool binary) { received.emplace_back(std::string(data), binary); });
    socket.closed.connect([&](int code, std::string_view) { closedWith.push_back(code); });

    service.connection->report({.kind = platform::WebSocketsClient::EventKind::Opened, .protocol = "chat"});
    EXPECT_TRUE(socket.pump());
    EXPECT_EQ(socket.getState(), WebSocket::State::Open);
    EXPECT_EQ(protocol, "chat");

    const std::string bytes("\x01\x02", 2);
    socket.send("hello");
    socket.sendBinary({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
    EXPECT_EQ(service.connection->sent, (std::vector<std::pair<std::string, bool>>{{"hello", false}, {bytes, true}}));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.ping("beat"); }), "unsupported");

    service.connection->buffered = 2;
    service.connection->report({.kind = platform::WebSocketsClient::EventKind::Received, .data = std::as_bytes(std::span(bytes)), .messageKind = platform::WebSocketConnectionClient::MessageKind::Binary});
    std::ignore = socket.pump();
    EXPECT_EQ(received, (std::vector<std::pair<std::string, bool>>{{bytes, true}}));
    EXPECT_EQ(socket.getBufferedAmount(), 2U);

    socket.close(1000, "done");
    EXPECT_EQ(service.connection->closedWith, 1000);
    EXPECT_EQ(service.connection->closeReason, "done");

    service.connection->report({.kind = platform::WebSocketsClient::EventKind::Closed, .closeCode = 1000, .message = "done"});
    std::ignore = socket.pump();
    EXPECT_EQ(socket.getState(), WebSocket::State::Closed);
    EXPECT_EQ(closedWith, std::vector<int>{1000});
    EXPECT_EQ(service.released, 1);
}

TEST_F(ContractWebSocketTest, ReportsAConnectionThatTheServiceRefusesAsAFailedAttempt) {
    service.refusal = "The browser refused the address.";
    WebSocket socket(jobs, "ws://example.com/live", withService());

    std::vector<std::string> failures;
    std::vector<int> closedWith;
    socket.failed.connect([&](const Failure& reason) { failures.emplace_back(reason.message); });
    socket.closed.connect([&](int code, std::string_view) { closedWith.push_back(code); });

    std::ignore = socket.pump();
    EXPECT_EQ(failures, std::vector<std::string>{"The browser refused the address."});
    EXPECT_EQ(closedWith, std::vector<int>{1006});
    EXPECT_EQ(socket.getState(), WebSocket::State::Closed);
    EXPECT_EQ(service.released, 0);
}

TEST_F(ContractWebSocketTest, ReleasesTheConnectionOfASocketThatGoesAwayWhileItConnects) {
    {
        WebSocket socket(jobs, "ws://example.com/live", withService());
        ASSERT_NE(service.connection, nullptr);
    }

    EXPECT_EQ(service.released, 1);
}

} // namespace haylen::net
