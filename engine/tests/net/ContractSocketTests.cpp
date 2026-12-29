#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/Socket.hpp"
#include "haylen/platform/SocketConnectionProvider.hpp"
#include "haylen/platform/SocketsProvider.hpp"

namespace haylen::net {

// Connects TCP sockets through a service `haylen.platform.Sockets` that the test drives, as the port of a console carries them.
class ContractSocketTest : public ::testing::Test {
  protected:
    // One connection of the service, which records what the socket asked of it and reports the events that the test sends.
    class Connection final : public platform::SocketConnectionProvider {
      public:
        Connection(HaylenCallback events, int& released) : listener(events), releases(released) {}

        void send(std::span<const std::byte> data) override {
            sent.emplace_back(reinterpret_cast<const char*>(data.data()), data.size());
        }

        void shutdownSend() override {
            ++shutdowns;
        }

        void close() noexcept override {
            ++closes;
        }

        [[nodiscard]] std::uint64_t getBufferedAmount() noexcept override {
            return buffered;
        }

        void release() noexcept override {
            ++releases;
            delete this;
        }

        void report(const platform::SocketsClient::Event& event) const {
            listener.invoke(platform::SocketsClient::Event::toC(event).header);
        }

        std::vector<std::string> sent;
        int shutdowns = 0;
        int closes = 0;
        std::uint64_t buffered = 0;

      private:
        core::ContractCallback listener;
        int& releases;
    };

    // Opens connections, or refuses every host with the reason of the platform while `refusal` holds one.
    class Service final : public platform::SocketsProvider {
      public:
        [[nodiscard]] platform::SocketConnectionClient connect(std::string_view host, std::int32_t port, const platform::SocketsClient::Options& options, HaylenCallback events) override {
            if (!refusal.empty()) {
                core::ContractCallback discarded(events);
                throw core::ContractError(HAYLEN_RESULT_FAILED, refusal);
            }

            address = std::string(host) + ":" + std::to_string(port);
            security = options.security;
            noDelay = options.noDelay;
            connection = new Connection(events, released);
            return connection->getClient();
        }

        Connection* connection = nullptr;
        std::string address;
        platform::SocketsClient::Security security{};
        bool noDelay = false;
        std::string refusal;
        int released = 0;
    };

    [[nodiscard]] Socket::Options withService() {
        return {.security = Socket::Security::Tls, .noDelay = true, .platformSockets = service.getClient()};
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    Service service;
};

TEST_F(ContractSocketTest, ExchangesBytesThroughTheServiceAndReleasesItsConnectionOnce) {
    Socket socket(jobs, "example.com", 7000, withService());
    ASSERT_NE(service.connection, nullptr);
    EXPECT_EQ(service.address, "example.com:7000");
    EXPECT_EQ(service.security, platform::SocketsClient::Security::Tls);
    EXPECT_TRUE(service.noDelay);

    std::vector<std::string> received;
    int ends = 0;
    int closes = 0;
    socket.received.connect([&](std::span<const std::uint8_t> data) { received.emplace_back(data.begin(), data.end()); });
    socket.ended.connect([&] { ++ends; });
    socket.closed.connect([&] { ++closes; });

    service.connection->report({.kind = platform::SocketsClient::EventKind::Opened});
    EXPECT_TRUE(socket.pump());
    EXPECT_EQ(socket.getState(), Socket::State::Open);

    const std::string bytes("\x01\x02", 2);
    socket.send({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
    EXPECT_EQ(service.connection->sent, std::vector<std::string>{bytes});
    EXPECT_EQ(socket.getBufferedAmount(), 2U);

    service.connection->buffered = 1;
    service.connection->report({.kind = platform::SocketsClient::EventKind::Received, .data = std::as_bytes(std::span(bytes))});
    std::ignore = socket.pump();
    EXPECT_EQ(received, std::vector<std::string>{bytes});
    EXPECT_EQ(socket.getBufferedAmount(), 1U);

    socket.shutdownSend();
    socket.shutdownSend();
    EXPECT_EQ(service.connection->shutdowns, 1);

    service.connection->report({.kind = platform::SocketsClient::EventKind::Ended});
    service.connection->report({.kind = platform::SocketsClient::EventKind::Closed});
    std::ignore = socket.pump();
    EXPECT_EQ(ends, 1);
    EXPECT_EQ(closes, 1);
    EXPECT_EQ(socket.getState(), Socket::State::Closed);
    EXPECT_EQ(service.released, 0);
}

TEST_F(ContractSocketTest, DeliversEveryEventOnceWhenAListenerFails) {
    Socket socket(jobs, "example.com", 7000, withService());
    ASSERT_NE(service.connection, nullptr);

    std::vector<std::string> received;
    int closes = 0;
    // clang-format off
    socket.received.connect([&received](std::span<const std::uint8_t> data) {
        received.emplace_back(data.begin(), data.end());
        if (received.size() == 1) {
            throw std::runtime_error("The first message fails.");
        }
    });
    // clang-format on
    socket.closed.connect([&closes] { ++closes; });

    const std::string first = "first";
    const std::string second = "second";
    service.connection->report({.kind = platform::SocketsClient::EventKind::Opened});
    service.connection->report({.kind = platform::SocketsClient::EventKind::Received, .data = std::as_bytes(std::span(first))});
    service.connection->report({.kind = platform::SocketsClient::EventKind::Received, .data = std::as_bytes(std::span(second))});
    service.connection->report({.kind = platform::SocketsClient::EventKind::Closed});
    EXPECT_THROW(std::ignore = socket.pump(), std::runtime_error);
    std::ignore = socket.pump();
    EXPECT_EQ(received, (std::vector<std::string>{first, second}));
    EXPECT_EQ(closes, 1);
}

TEST_F(ContractSocketTest, ReportsAFailureOfTheServiceWithTheAddressOfTheSocket) {
    Socket socket(jobs, "example.com", 7000, withService());
    ASSERT_NE(service.connection, nullptr);

    std::vector<std::string> failures;
    std::vector<Failure::Code> codes;
    // clang-format off
    socket.failed.connect([&](const Failure& failure) {
        failures.emplace_back(failure.message);
        codes.push_back(failure.code);
    });
    // clang-format on

    service.connection->report({.kind = platform::SocketsClient::EventKind::Failed, .code = "timeout", .message = "The host did not answer."});
    service.connection->report({.kind = platform::SocketsClient::EventKind::Closed});
    std::ignore = socket.pump();
    EXPECT_EQ(failures, std::vector<std::string>{"The connection to \"example.com:7000\" failed. The host did not answer."});
    EXPECT_EQ(codes, std::vector<Failure::Code>{Failure::Code::Timeout});
    EXPECT_EQ(socket.getState(), Socket::State::Closed);
}

TEST_F(ContractSocketTest, ReportsAConnectionThatTheServiceRefusesAsAFailedAttempt) {
    service.refusal = "The console refused the host.";
    Socket socket(jobs, "example.com", 7000, withService());

    std::vector<std::string> failures;
    int closes = 0;
    socket.failed.connect([&](const Failure& failure) { failures.emplace_back(failure.message); });
    socket.closed.connect([&] { ++closes; });

    std::ignore = socket.pump();
    EXPECT_EQ(failures, std::vector<std::string>{"The connection to \"example.com:7000\" failed. The console refused the host."});
    EXPECT_EQ(closes, 1);
    EXPECT_EQ(socket.getState(), Socket::State::Closed);
    EXPECT_EQ(service.released, 0);
}

TEST_F(ContractSocketTest, ClosesThroughTheServiceAndReleasesTheConnectionOfASocketThatGoesAway) {
    {
        Socket socket(jobs, "example.com", 7000, withService());
        ASSERT_NE(service.connection, nullptr);
        socket.close();
        EXPECT_EQ(service.connection->closes, 1);
    }

    EXPECT_EQ(service.released, 1);
}

} // namespace haylen::net
