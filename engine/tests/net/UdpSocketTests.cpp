#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/UdpSocket.hpp"
#include "support/ContractFailure.hpp"

namespace haylen::net {

// Binds sockets to ports of this machine and polls the event loop of their job system as the frames of the engine do.
class UdpSocketTest : public ::testing::Test {
  protected:
    struct Datagram {
        std::string data{};
        std::string host;
        int port = 0;
    };

    struct Seen {
        std::vector<std::string> events;
        std::vector<Datagram> datagrams;
        std::string failure;
    };

    static constexpr std::chrono::milliseconds kPollBudget{5};
    static constexpr int kSettlePolls = 50;

    [[nodiscard]] static std::span<const std::uint8_t> bytesOf(std::string_view text) {
        return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static void record(UdpSocket& socket, Seen& seen) {
        std::ignore = socket.opened.connect([&seen] { seen.events.emplace_back("opened"); });
        // clang-format off
        std::ignore = socket.received.connect([&seen](std::span<const std::uint8_t> bytes, std::string_view host, int port) {
            seen.datagrams.push_back({.data = std::string(bytes.begin(), bytes.end()), .host = std::string(host), .port = port});
        });
        // clang-format on
        std::ignore = socket.failed.connect([&seen](const Failure& reason) { seen.failure = reason.message; });
        std::ignore = socket.closed.connect([&seen] { seen.events.emplace_back("closed"); });
    }

    bool pumpUntil(const std::vector<UdpSocket*>& sockets, const std::function<bool()>& done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < deadline) {
            std::ignore = jobs.poll(kPollBudget);
            for (UdpSocket* socket : sockets) {
                socket->pump();
            }

            if (done()) {
                return true;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        return false;
    }

    // Polls the event loop and pumps the socket for a while, and answers whether any pump delivered something.
    bool settle(UdpSocket& socket) {
        bool delivered = false;
        for (int poll = 0; poll < kSettlePolls; ++poll) {
            std::ignore = jobs.poll(kPollBudget);
            delivered = socket.pump() || delivered;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        return delivered;
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
};

// Two sockets on ports that the system picked carry datagrams both ways, each with the address and the port of its sender, and the bytes sent count until the socket sent them.
TEST_F(UdpSocketTest, CarriesDatagramsBothWaysWithTheirSender) {
    UdpSocket first(jobs, {.host = "127.0.0.1"});
    UdpSocket second(jobs, {.host = "127.0.0.1"});
    Seen firstSeen;
    Seen secondSeen;
    record(first, firstSeen);
    record(second, secondSeen);
    EXPECT_EQ(first.getState(), UdpSocket::State::Binding);
    EXPECT_EQ(first.getPort(), 0);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { first.send("127.0.0.1", 9, bytesOf("early")); }), "notOpen");

    ASSERT_TRUE(pumpUntil({&first, &second}, [&] { return first.getState() == UdpSocket::State::Open && second.getState() == UdpSocket::State::Open; }));
    EXPECT_GT(first.getPort(), 0);
    EXPECT_NE(first.getPort(), second.getPort());

    first.send("127.0.0.1", second.getPort(), bytesOf("ping"));
    EXPECT_EQ(first.getBufferedAmount(), 4U);
    ASSERT_TRUE(pumpUntil({&first, &second}, [&] { return !secondSeen.datagrams.empty(); }));
    EXPECT_EQ(first.getBufferedAmount(), 0U);
    ASSERT_EQ(secondSeen.datagrams.size(), 1U);
    EXPECT_EQ(secondSeen.datagrams[0].data, "ping");
    EXPECT_EQ(secondSeen.datagrams[0].host, "127.0.0.1");
    EXPECT_EQ(secondSeen.datagrams[0].port, first.getPort());

    second.send(secondSeen.datagrams[0].host, secondSeen.datagrams[0].port, bytesOf("pong"));
    ASSERT_TRUE(pumpUntil({&first, &second}, [&] { return !firstSeen.datagrams.empty(); }));
    EXPECT_EQ(firstSeen.datagrams[0].data, "pong");
    EXPECT_EQ(firstSeen.datagrams[0].port, second.getPort());
    EXPECT_EQ(firstSeen.events, (std::vector<std::string>{"opened"}));
    EXPECT_EQ(firstSeen.failure, "");
}

// The end of a frame hands the system what the frame sent, so it leaves without another turn of the event loop, which the next frame alone brings.
TEST_F(UdpSocketTest, SendsWithTheFlushOfTheFrame) {
    core::JobSystem otherJobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    UdpSocket sender(otherJobs, {.host = "127.0.0.1"});
    UdpSocket receiver(jobs, {.host = "127.0.0.1", .receiveBuffer = UdpSocket::kServerReceiveBuffer});
    Seen seen;
    record(receiver, seen);
    // clang-format off
    ASSERT_TRUE(pumpUntil({&sender, &receiver}, [&] {
        std::ignore = otherJobs.poll(kPollBudget);
        return sender.getState() == UdpSocket::State::Open && receiver.getState() == UdpSocket::State::Open;
    }));
    // clang-format on

    sender.send("127.0.0.1", receiver.getPort(), bytesOf("state"));
    EXPECT_FALSE(settle(receiver));
    sender.flush();
    EXPECT_TRUE(pumpUntil({&receiver}, [&seen] { return !seen.datagrams.empty(); }));
}

// Many datagrams sent in one frame arrive as separate datagrams, never joined into one.
TEST_F(UdpSocketTest, KeepsEveryDatagramApart) {
    UdpSocket sender(jobs, {.host = "127.0.0.1"});
    UdpSocket receiver(jobs, {.host = "127.0.0.1"});
    Seen seen;
    record(receiver, seen);
    ASSERT_TRUE(pumpUntil({&sender, &receiver}, [&] { return sender.getState() == UdpSocket::State::Open && receiver.getState() == UdpSocket::State::Open; }));

    const std::vector<std::string> sent{"a", "bb", "ccc"};
    for (const std::string& text : sent) {
        sender.send("127.0.0.1", receiver.getPort(), bytesOf(text));
    }

    ASSERT_TRUE(pumpUntil({&sender, &receiver}, [&] { return seen.datagrams.size() == sent.size(); }));
    std::vector<std::string> arrived;
    for (const Datagram& datagram : seen.datagrams) {
        arrived.push_back(datagram.data);
    }

    std::ranges::sort(arrived);
    EXPECT_EQ(arrived, sent);
}

// A port that another socket holds fails the second socket with a sentence that names its address and ends with the hint, and the socket closes without opening.
TEST_F(UdpSocketTest, FailsAndClosesOnAPortThatAnotherSocketHolds) {
    UdpSocket holder(jobs, {.host = "127.0.0.1"});
    ASSERT_TRUE(pumpUntil({&holder}, [&] { return holder.getState() == UdpSocket::State::Open; }));

    UdpSocket second(jobs, {.host = "127.0.0.1", .port = holder.getPort(), .failureHint = "Check the network access of the app."});
    Seen seen;
    record(second, seen);
    ASSERT_TRUE(pumpUntil({&second}, [&] { return second.getState() == UdpSocket::State::Closed; }));
    EXPECT_EQ(seen.events, (std::vector<std::string>{"closed"}));
    EXPECT_TRUE(seen.failure.starts_with("The UDP socket on \"127.0.0.1:" + std::to_string(holder.getPort()) + "\" failed.")) << seen.failure;
    EXPECT_TRUE(seen.failure.ends_with(" Check the network access of the app.")) << seen.failure;
}

// A socket that the app closes while it binds never opens, and its closed event follows on the next pump.
TEST_F(UdpSocketTest, NeverOpensOnceClosedWhileItBinds) {
    UdpSocket socket(jobs, {.host = "127.0.0.1"});
    Seen seen;
    record(socket, seen);
    socket.close();
    EXPECT_EQ(socket.getState(), UdpSocket::State::Binding);

    ASSERT_TRUE(pumpUntil({&socket}, [&] { return socket.getState() == UdpSocket::State::Closed; }));
    EXPECT_FALSE(settle(socket));
    EXPECT_EQ(seen.events, (std::vector<std::string>{"closed"}));
}

// A socket that the app closes and lets go of right after still sends the datagrams it sent before.
TEST_F(UdpSocketTest, SendsWhatItSentBeforeItClosed) {
    UdpSocket receiver(jobs, {.host = "127.0.0.1"});
    Seen seen;
    record(receiver, seen);
    auto sender = std::make_unique<UdpSocket>(jobs, UdpSocket::Options{.host = "127.0.0.1"});
    ASSERT_TRUE(pumpUntil({sender.get(), &receiver}, [&] { return sender->getState() == UdpSocket::State::Open && receiver.getState() == UdpSocket::State::Open; }));

    sender->send("127.0.0.1", receiver.getPort(), bytesOf("goodbye"));
    sender->close();
    sender.reset();
    ASSERT_TRUE(pumpUntil({&receiver}, [&] { return !seen.datagrams.empty(); }));
    EXPECT_EQ(seen.datagrams[0].data, "goodbye");
}

// A socket that its owner detached, such as when the engine stops, reports nothing of the datagrams that reach its port after.
TEST_F(UdpSocketTest, ReportsNothingOnceDetached) {
    UdpSocket sender(jobs, {.host = "127.0.0.1"});
    UdpSocket receiver(jobs, {.host = "127.0.0.1"});
    Seen seen;
    record(receiver, seen);
    ASSERT_TRUE(pumpUntil({&sender, &receiver}, [&] { return sender.getState() == UdpSocket::State::Open && receiver.getState() == UdpSocket::State::Open; }));

    sender.send("127.0.0.1", receiver.getPort(), bytesOf("late"));
    receiver.detach();
    EXPECT_EQ(receiver.getState(), UdpSocket::State::Closed);
    EXPECT_FALSE(settle(receiver));
    EXPECT_TRUE(seen.datagrams.empty());
    EXPECT_EQ(seen.events, (std::vector<std::string>{"opened"}));
}

// A socket that nobody pumps, such as one of a minimized window, holds a bounded number of bytes, and it reads on once it is pumped.
TEST_F(UdpSocketTest, HoldsABoundedNumberOfBytesUntilItIsPumped) {
    static constexpr std::size_t kDatagrams = 1024;
    static constexpr std::size_t kDatagramsPerRound = 4;
    static constexpr std::size_t kDatagramSize = 8192;
    static constexpr std::size_t kMegabyte = std::size_t{1024} * 1024;
    UdpSocket sender(jobs, {.host = "127.0.0.1"});
    UdpSocket receiver(jobs, {.host = "127.0.0.1"});
    ASSERT_TRUE(pumpUntil({&sender, &receiver}, [&] { return sender.getState() == UdpSocket::State::Open && receiver.getState() == UdpSocket::State::Open; }));

    std::size_t delivered = 0;
    std::string last;
    // clang-format off
    std::ignore = receiver.received.connect([&delivered, &last](std::span<const std::uint8_t> bytes, std::string_view, int) {
        delivered += bytes.size();
        last.assign(bytes.begin(), bytes.end());
    });
    // clang-format on

    const std::vector<std::uint8_t> datagram(kDatagramSize, 1);
    for (std::size_t sent = 0; sent < kDatagrams; sent += kDatagramsPerRound) {
        for (std::size_t index = 0; index < kDatagramsPerRound; ++index) {
            sender.send("127.0.0.1", receiver.getPort(), datagram);
        }

        ASSERT_TRUE(pumpUntil({&sender}, [&] { return sender.getBufferedAmount() == 0; }));
    }

    // The 8 MiB that were sent pass the bound of 4 MiB by far, and one read of the event loop may pass it by its batch.
    receiver.pump();
    EXPECT_GT(delivered, 3 * kMegabyte);
    EXPECT_LT(delivered, 5 * kMegabyte);

    std::ignore = settle(receiver);
    sender.send("127.0.0.1", receiver.getPort(), bytesOf("after"));
    EXPECT_TRUE(pumpUntil({&sender, &receiver}, [&] { return last == "after"; }));
}

// The system refuses a datagram to every machine of the network from a socket that did not ask for it, which loses that datagram alone.
TEST_F(UdpSocketTest, StaysOpenOnceTheSystemRefusesADatagram) {
    UdpSocket socket(jobs);
    Seen seen;
    record(socket, seen);
    ASSERT_TRUE(pumpUntil({&socket}, [&] { return socket.getState() == UdpSocket::State::Open; }));

    socket.send("255.255.255.255", socket.getPort(), bytesOf("everyone"));
    ASSERT_TRUE(pumpUntil({&socket}, [&] { return !seen.failure.empty(); }));
    EXPECT_EQ(socket.getState(), UdpSocket::State::Open);

    socket.send("127.0.0.1", socket.getPort(), bytesOf("still here"));
    ASSERT_TRUE(pumpUntil({&socket}, [&] { return !seen.datagrams.empty(); }));
    EXPECT_EQ(seen.datagrams[0].data, "still here");
}

// Options and sends that UDP cannot carry fail at once with a sentence that says what the socket takes.
TEST_F(UdpSocketTest, RefusesWhatUdpCannotCarry) {
    EXPECT_THROW(UdpSocket(jobs, {.host = ""}), std::invalid_argument);
    EXPECT_THROW(UdpSocket(jobs, {.port = -1}), std::invalid_argument);
    EXPECT_THROW(UdpSocket(jobs, {.port = 65536}), std::invalid_argument);

    UdpSocket socket(jobs, {.host = "127.0.0.1"});
    ASSERT_TRUE(pumpUntil({&socket}, [&] { return socket.getState() == UdpSocket::State::Open; }));
    const std::vector<std::uint8_t> tooLarge(UdpSocket::kMaxDatagramSize + 1, 0);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { socket.send("127.0.0.1", socket.getPort(), tooLarge); }), "tooLarge");
    EXPECT_THROW(socket.send("127.0.0.1", 0, bytesOf("x")), std::invalid_argument);
    EXPECT_THROW(socket.send("", socket.getPort(), bytesOf("x")), std::invalid_argument);
}

} // namespace haylen::net
