#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/Socket.hpp"
#include "support/ContractFailure.hpp"
#include "support/LoopbackServer.hpp"

namespace haylen::net {

// Connects sockets to servers of this machine, which run on an event loop of their own, while the tests poll the event loop of their job system for the client as the frames of the engine do.
class SocketTest : public ::testing::Test {
  protected:
    static constexpr std::chrono::milliseconds kPollBudget{5};
    static constexpr int kSettlePolls = 50;

    // Echoes what the client sends until the client ends its side, then ends its own.
    static void echo(test::LoopbackPeer& peer) {
        while (const std::optional<std::string> bytes = peer.read()) {
            if (!peer.write(*bytes)) {
                return;
            }
        }

        peer.shutdownSend();
    }

    [[nodiscard]] static std::span<const std::uint8_t> bytesOf(std::string_view text) {
        return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    // Records the events of the socket in the order they fire, with the bytes it received joined.
    void record(Socket& socket) {
        std::ignore = socket.opened.connect([this] { events.emplace_back("opened"); });
        // clang-format off
        std::ignore = socket.received.connect([this](std::span<const std::uint8_t> bytes) {
            received.append(bytes.begin(), bytes.end());
            if (events.empty() || events.back() != "received") {
                events.emplace_back("received");
            }
        });
        // clang-format on
        std::ignore = socket.failed.connect([this](const Failure& reason) { failure = reason.message; });
        std::ignore = socket.ended.connect([this] { events.emplace_back("ended"); });
        std::ignore = socket.closed.connect([this] { events.emplace_back("closed"); });
    }

    bool pumpUntil(Socket& socket, const std::function<bool()>& done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < deadline) {
            std::ignore = jobs.poll(kPollBudget);
            socket.pump();
            if (done()) {
                return true;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        return false;
    }

    // Polls the event loop and pumps the socket for a while, and answers whether any pump delivered something.
    bool settle(Socket& socket) {
        bool delivered = false;
        for (int poll = 0; poll < kSettlePolls; ++poll) {
            std::ignore = jobs.poll(kPollBudget);
            delivered = socket.pump() || delivered;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        return delivered;
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    std::vector<std::string> events;
    std::string received;
    std::string failure;
};

// The socket opens, carries bytes both ways, reads the end of what the server sends and closes once both sides ended, with the bytes it sent counted until the connection wrote them.
TEST_F(SocketTest, ExchangesBytesAndClosesOnceBothSidesEnd) {
    test::LoopbackServer server(&SocketTest::echo);
    Socket socket(jobs, "127.0.0.1", server.getPort(), {.noDelay = true});
    record(socket);
    EXPECT_EQ(socket.getState(), Socket::State::Connecting);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.send(bytesOf("early")); }), "notOpen");

    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == Socket::State::Open; }));
    socket.send(bytesOf("hello "));
    socket.send(bytesOf("socket"));
    EXPECT_EQ(socket.getBufferedAmount(), 12U);
    ASSERT_TRUE(pumpUntil(socket, [&] { return received == "hello socket"; }));
    EXPECT_EQ(socket.getBufferedAmount(), 0U);

    socket.shutdownSend();
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.send(bytesOf("late")); }), "notOpen");
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == Socket::State::Closed; }));
    EXPECT_EQ(events, (std::vector<std::string>{"opened", "received", "ended", "closed"}));
    EXPECT_EQ(failure, "");
}

// A server that refuses the connection fails the socket with a sentence that names the address and ends with the hint, and the socket closes without opening.
TEST_F(SocketTest, FailsAndClosesWhenTheServerRefusesTheConnection) {
    const int port = test::LoopbackServer::findRefusedPort();
    Socket socket(jobs, "127.0.0.1", port, {.failureHint = "Check the network access of the app."});
    record(socket);

    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == Socket::State::Closed; }));
    EXPECT_EQ(events, (std::vector<std::string>{"closed"}));
    EXPECT_TRUE(failure.starts_with("The connection to \"127.0.0.1:" + std::to_string(port) + "\" failed.")) << failure;
    EXPECT_TRUE(failure.ends_with(" Check the network access of the app.")) << failure;
}

// A socket that the app closes while it connects never opens, and its closed event follows on the next pump.
TEST_F(SocketTest, NeverOpensOnceClosedWhileItConnects) {
    test::LoopbackServer server(&SocketTest::echo);
    Socket socket(jobs, "127.0.0.1", server.getPort());
    record(socket);
    socket.close();
    EXPECT_EQ(socket.getState(), Socket::State::Connecting);

    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == Socket::State::Closed; }));
    EXPECT_FALSE(settle(socket));
    EXPECT_EQ(events, (std::vector<std::string>{"closed"}));
}

// A socket that its owner detached, such as when the engine stops, reports nothing of what the server sends after.
TEST_F(SocketTest, ReportsNothingOnceDetached) {
    // clang-format off
    test::LoopbackServer server([](test::LoopbackPeer& peer) {
        std::ignore = peer.read();
        std::ignore = peer.write("late");
        std::ignore = peer.read();
    });
    // clang-format on
    Socket socket(jobs, "127.0.0.1", server.getPort());
    record(socket);
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == Socket::State::Open; }));

    socket.send(bytesOf("go"));
    socket.detach();
    EXPECT_EQ(socket.getState(), Socket::State::Closed);
    EXPECT_FALSE(settle(socket));

    EXPECT_EQ(events, (std::vector<std::string>{"opened"}));
    EXPECT_EQ(received, "");
}

// A script may send after the event loop saw the connection end and before the frame delivers the closed event.
// An app that takes nothing for a while, such as one that loads a level, holds the server back instead of keeping all that it sends, and then reads every byte in its order.
TEST_F(SocketTest, HoldsAServerBackWhileTheAppTakesNothingAndLosesNoByte) {
    constexpr std::size_t kPieceSize = std::size_t{256} * 1024;
    constexpr std::size_t kPieces = 256;
    const auto written = std::make_shared<std::atomic<std::size_t>>(0);
    // clang-format off
    test::LoopbackServer server([written](test::LoopbackPeer& peer) {
        for (std::size_t piece = 0; piece < kPieces && peer.write(std::string(kPieceSize, static_cast<char>(piece))); ++piece) {
            written->fetch_add(1);
        }

        peer.shutdownSend();
    });
    // clang-format on
    Socket socket(jobs, "127.0.0.1", server.getPort());
    record(socket);
    for (int poll = 0; poll < kSettlePolls * 4; ++poll) {
        std::ignore = jobs.poll(kPollBudget);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    EXPECT_GT(written->load(), 0U);
    EXPECT_LT(written->load(), kPieces);

    ASSERT_TRUE(pumpUntil(socket, [&] { return received.size() == kPieces * kPieceSize; })) << received.size();
    for (std::size_t piece = 0; piece < kPieces; ++piece) {
        ASSERT_EQ(received[piece * kPieceSize], static_cast<char>(piece));
        ASSERT_EQ(received[(piece + 1) * kPieceSize - 1], static_cast<char>(piece));
    }
}

TEST_F(SocketTest, TakesASendAfterTheConnectionEndedAndBeforeItSaysSo) {
    // clang-format off
    test::LoopbackServer server([](test::LoopbackPeer& peer) {
        std::ignore = peer.read(1);
        peer.close();
    });
    // clang-format on
    Socket socket(jobs, "127.0.0.1", server.getPort());
    record(socket);
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == Socket::State::Open; }));

    socket.send(bytesOf("two bytes"));
    for (int poll = 0; poll < kSettlePolls; ++poll) {
        std::ignore = jobs.poll(kPollBudget);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    EXPECT_NO_THROW(socket.send(bytesOf("late")));
    EXPECT_NO_THROW(socket.shutdownSend());
    ASSERT_TRUE(pumpUntil(socket, [&] { return socket.getState() == Socket::State::Closed; }));
}

TEST_F(SocketTest, RefusesAHostAPortOrATimeoutThatItCannotUse) {
    // clang-format off
    const auto refusal = [this](const std::string& host, int port, Socket::Options options) {
        try {
            Socket socket(jobs, host, port, std::move(options));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string("accepted");
    };
    // clang-format on

    EXPECT_EQ(refusal("", 80, {}), "A socket needs the name or the address of the host to connect to.");
    EXPECT_EQ(refusal("127.0.0.1", 0, {}), "A socket connects to a port between 1 and 65535, and 0 is not one.");
    EXPECT_EQ(refusal("127.0.0.1", 65536, {}), "A socket connects to a port between 1 and 65535, and 65536 is not one.");
    EXPECT_EQ(refusal("127.0.0.1", 80, {.connectTimeout = 0.0F}), "A socket needs a connect timeout above 0 and at most 3600 seconds.");
}

} // namespace haylen::net
