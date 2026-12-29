#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/ByteWriter.hpp"
#include "haylen/net/Peer.hpp"
#include "net/UdpConnection.hpp"
#include "net/UdpProtocol.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::net {

// Runs two connections over a simulated network on a clock of the test, which loses, doubles, delays and reorders their packets with a fixed seed, so every run sees the same network.
class UdpConnectionTest : public ::testing::Test {
  protected:
    struct Network {
        double loss = 0.0;
        double duplication = 0.0;
        double delay = 0.01;
        double jitter = 0.0;
        // The bytes that the slowest part of the way carries in a second, or 0 for one that carries everything, and the seconds that a packet waits there at most before the way drops it.
        double bandwidth = 0.0;
        double queue = 0.0;
    };

    struct Message {
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        std::string data;
    };

    // The packets on their way in one direction, each with the time it arrives, so a packet with a longer delay arrives after a later one.
    struct Link {
        struct Flight {
            std::vector<std::byte> bytes;
            double arrival = 0.0;
        };

        Network network;
        std::vector<Flight> flights;
        std::vector<Flight> due;
        double busyUntil = 0.0;
        // The packets with messages that the network took, and the ones of them that it lost.
        std::size_t taken = 0;
        std::size_t lost = 0;
    };

    static constexpr double kStep = 0.01;

    // The bytes in a second of a full line, a megabit as a phone sends with a weak signal.
    static constexpr double kBandwidth = 125000.0;
    static constexpr std::uint64_t kMaxMessageSize = 65536;

    [[nodiscard]] static std::vector<std::byte> bytesOf(const std::string& text) {
        const auto* first = reinterpret_cast<const std::byte*>(text.data());
        return {first, first + text.size()};
    }

    [[nodiscard]] static std::string textOf(std::span<const std::byte> bytes) {
        return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }

    // A message whose text tells its channel and number, padded to the size so a message of several pieces checks every byte.
    [[nodiscard]] static std::string makeMessage(char channel, int number, std::size_t size) {
        std::string text = std::string(1, channel) + std::to_string(number) + ":";
        while (text.size() < size) {
            text += static_cast<char>('a' + ((text.size() + static_cast<std::size_t>(number)) % 26));
        }

        return text;
    }

    void setNetwork(const Network& network) {
        forward.network = network;
        backward.network = network;
    }

    // Starts two new connections over another network, with nothing on the way.
    void restart(const Network& network) {
        first = UdpConnection{1, kMaxMessageSize, now};
        second = UdpConnection{1, kMaxMessageSize, now};
        forward = {};
        backward = {};
        firstReceived.clear();
        secondReceived.clear();
        streamed = 0;
        setNetwork(network);
    }

    // The seconds that a packet waits for the packets before it on a way of a bounded bandwidth, or a negative number for one that finds the queue full.
    [[nodiscard]] double queueBehind(Link& link, std::size_t size) const {
        if (link.network.bandwidth <= 0.0) {
            return 0.0;
        }

        const double start = std::max(now, link.busyUntil);
        if (start - now > link.network.queue) {
            return -1.0;
        }

        link.busyUntil = start + (static_cast<double>(size) / link.network.bandwidth);
        return link.busyUntil - now;
    }

    void carry(Link& link, std::span<const std::byte> bytes) {
        const bool holdsMessages = bytes.size() > UdpProtocol::kDataHeaderSize;
        link.taken += holdsMessages ? 1 : 0;
        const double wait = queueBehind(link, bytes.size());
        if (wait < 0.0 || chance(random) < link.network.loss) {
            link.lost += holdsMessages ? 1 : 0;
            return;
        }

        const int copies = chance(random) < link.network.duplication ? 2 : 1;
        for (int copy = 0; copy < copies; ++copy) {
            const double arrival = now + wait + link.network.delay + (chance(random) * link.network.jitter);
            link.flights.push_back({.bytes = {bytes.begin(), bytes.end()}, .arrival = arrival});
        }
    }

    void arrive(Link& link, UdpConnection& connection, std::vector<Message>& received) {
        link.due.clear();
        // clang-format off
        std::erase_if(link.flights, [&](Link::Flight& flight) {
            if (flight.arrival > now) {
                return false;
            }

            link.due.push_back(std::move(flight));
            return true;
        });
        // clang-format on
        // The packets of one step arrive at the same time, and a network without jitter keeps their order.
        std::ranges::stable_sort(link.due, {}, &Link::Flight::arrival);
        for (const Link::Flight& flight : link.due) {
            connection.read(flight.bytes, now, [&received](Peer::Channel channel, std::span<const std::byte> data) { received.push_back({.channel = channel, .data = textOf(data)}); });
        }
    }

    // Moves the clock one step: both sides write what is due, and the packets that reached their time arrive.
    void step() {
        now += kStep;
        first.write(now, [this](std::span<const std::byte> bytes) { carry(forward, bytes); });
        second.write(now, [this](std::span<const std::byte> bytes) { carry(backward, bytes); });
        arrive(forward, second, secondReceived);
        arrive(backward, first, firstReceived);
    }

    [[nodiscard]] bool stepUntil(const std::function<bool()>& done, double seconds) {
        for (double end = now + seconds; now < end;) {
            step();
            if (done()) {
                return true;
            }
        }

        return false;
    }

    // Lets the network carry what is still on its way, such as the doubles of packets that already arrived.
    void runFor(double seconds) {
        for (double end = now + seconds; now < end;) {
            step();
        }
    }

    // Sends unreliable messages of one size at an even rate, as a game sends its state.
    void streamFor(double seconds, double messagesPerSecond, std::size_t size) {
        const std::vector<std::byte> message = bytesOf(makeMessage('x', 0, size));
        double next = now;
        for (double end = now + seconds; now < end;) {
            for (; next <= now; next += 1.0 / messagesPerSecond) {
                first.send(Peer::Channel::Unreliable, message);
                ++streamed;
            }

            step();
        }
    }

    // Lets time pass while the first side streams to an app that stands still, as while it loads: the second side neither reads nor writes, and what arrives waits in its socket.
    void streamToAPause(double seconds, std::size_t size) {
        const std::vector<std::byte> message = bytesOf(makeMessage('x', 0, size));
        for (double end = now + seconds; now < end;) {
            now += kStep;
            first.send(Peer::Channel::Unreliable, message);
            ++streamed;
            first.write(now, [this](std::span<const std::byte> bytes) { carry(forward, bytes); });
            arrive(backward, first, firstReceived);
        }
    }

    [[nodiscard]] std::vector<std::string> received(Peer::Channel channel) const {
        std::vector<std::string> texts;
        for (const Message& message : secondReceived) {
            if (message.channel == channel) {
                texts.push_back(message.data);
            }
        }

        return texts;
    }

    double now = 0.0;
    std::mt19937 random{7};
    std::uniform_real_distribution<double> chance{0.0, 1.0};
    UdpConnection first{1, kMaxMessageSize, 0.0};
    UdpConnection second{1, kMaxMessageSize, 0.0};
    std::size_t streamed = 0;
    Link forward;
    Link backward;
    std::vector<Message> firstReceived;
    std::vector<Message> secondReceived;
};

// Under loss, doubled packets, delay and reordering, the ordered channel delivers every message once in its order, the unordered channel every message once, and the unreliable channel whole messages at most once, messages of several pieces included.
TEST_F(UdpConnectionTest, DeliversWhatEachChannelPromisesOverABadNetwork) {
    setNetwork({.loss = 0.2, .duplication = 0.1, .delay = 0.03, .jitter = 0.05});
    std::vector<std::string> ordered;
    std::vector<std::string> unordered;
    std::vector<std::string> unreliable;
    for (int number = 0; number < 300; ++number) {
        const std::size_t size = number % 25 == 0 ? 5000 : 40;
        ordered.push_back(makeMessage('o', number, size));
        unordered.push_back(makeMessage('u', number, size));
        unreliable.push_back(makeMessage('x', number, std::min<std::size_t>(size, UdpConnection::kMaxUnreliableSize)));
        first.send(Peer::Channel::ReliableOrdered, bytesOf(ordered.back()));
        first.send(Peer::Channel::ReliableUnordered, bytesOf(unordered.back()));
        first.send(Peer::Channel::Unreliable, bytesOf(unreliable.back()));
        if (number % 10 == 9) {
            step();
        }
    }

    ASSERT_TRUE(stepUntil([&] { return received(Peer::Channel::ReliableOrdered).size() == ordered.size() && received(Peer::Channel::ReliableUnordered).size() == unordered.size(); }, 120.0));
    runFor(1.0);
    EXPECT_EQ(received(Peer::Channel::ReliableOrdered), ordered);

    std::vector<std::string> unorderedArrived = received(Peer::Channel::ReliableUnordered);
    std::ranges::sort(unorderedArrived);
    std::ranges::sort(unordered);
    EXPECT_EQ(unorderedArrived, unordered);

    std::vector<std::string> unreliableArrived = received(Peer::Channel::Unreliable);
    std::ranges::sort(unreliableArrived);
    EXPECT_EQ(std::ranges::adjacent_find(unreliableArrived), unreliableArrived.end());
    EXPECT_FALSE(unreliableArrived.empty());
    for (const std::string& text : unreliableArrived) {
        EXPECT_NE(std::ranges::find(unreliable, text), unreliable.end()) << text.substr(0, 16);
    }
}

// The round trip that the connection measures follows the delay of the network both ways, and the loss it measures follows the share of packets that the network drops.
TEST_F(UdpConnectionTest, MeasuresTheRoundTripAndTheLoss) {
    setNetwork({.loss = 0.1, .delay = 0.05});
    for (int frame = 0; frame < 2000; ++frame) {
        first.send(Peer::Channel::Unreliable, bytesOf("State of the frame."));
        second.send(Peer::Channel::Unreliable, bytesOf("State of the frame."));
        step();
    }

    const Peer::Stats stats = first.getStats();
    EXPECT_GE(stats.roundTrip, 0.09);
    EXPECT_LE(stats.roundTrip, 0.13);
    EXPECT_GE(stats.loss, 0.05F);
    EXPECT_LE(stats.loss, 0.2F);
    EXPECT_GT(stats.sentBytes, 0U);
    EXPECT_GT(second.getStats().receivedBytes, 0U);
}

// The congestion window grows while every packet arrives and shrinks once the network loses most of them.
TEST_F(UdpConnectionTest, ShrinksItsCongestionWindowWhenTheNetworkLosesPackets) {
    const std::string payload = makeMessage('o', 0, UdpConnection::kPieceSize);
    for (int frame = 0; frame < 300; ++frame) {
        for (int message = 0; message < 8; ++message) {
            first.send(Peer::Channel::ReliableOrdered, bytesOf(payload));
        }

        step();
    }

    const double grown = first.getCongestionWindow();
    EXPECT_GT(grown, 16.0 * UdpProtocol::kMaxPacketSize);

    setNetwork({.loss = 0.5, .delay = 0.01});
    for (int frame = 0; frame < 100; ++frame) {
        first.send(Peer::Channel::ReliableOrdered, bytesOf(payload));
        step();
    }

    EXPECT_LT(first.getCongestionWindow(), grown / 2.0);
}

// A mobile line that loses a few packets loses only those: the connection drops no unreliable message by itself, whatever the round trip.
TEST_F(UdpConnectionTest, DropsNoUnreliableMessageOnALineThatLosesAFewPackets) {
    for (const std::size_t size : {std::size_t{100}, std::size_t{1000}}) {
        for (const double roundTrip : {0.1, 0.15, 0.25}) {
            for (const double loss : {0.01, 0.02, 0.05}) {
                restart({.loss = loss, .delay = roundTrip / 2.0});
                streamFor(60.0, 60.0, size);
                const std::size_t lost = forward.lost;
                runFor(1.0);
                EXPECT_EQ(secondReceived.size(), streamed - lost) << "Of " << streamed << " messages of " << size << " bytes the network lost " << lost << ", with a round trip of " << roundTrip << " seconds and a loss of " << loss << ".";
            }
        }
    }
}

// Answers that come late because the other app stood still tell nothing about the line, so the messages to it all leave, also during its next pause.
TEST_F(UdpConnectionTest, DropsNoUnreliableMessageToAnAppThatStandsStill) {
    for (const double roundTrip : {0.03, 0.06, 0.15}) {
        for (const double pause : {0.2, 0.4, 0.6}) {
            restart({.delay = roundTrip / 2.0});
            // Each pause meets another moment of a round trip.
            for (int round = 0; round < 20; ++round) {
                streamFor(1.5 + (round * kStep), 60.0, 200);
                streamToAPause(pause, 200);
            }

            runFor(1.0);
            EXPECT_EQ(secondReceived.size(), streamed) << "After pauses of " << pause << " seconds, with a round trip of " << roundTrip << " seconds.";
        }
    }
}

// An app that sends twice what the line carries fills it and keeps its queue short, although the line would hold the packets of a whole second before it drops one.
TEST_F(UdpConnectionTest, KeepsTheQueueOfAFullLineShort) {
    restart({.delay = 0.05, .bandwidth = kBandwidth, .queue = 1.0});
    streamFor(10.0, 250.0, 1000);
    secondReceived.clear();
    double longest = 0.0;
    for (int round = 0; round < 60; ++round) {
        streamFor(1.0, 250.0, 1000);
        longest = std::max(longest, first.getStats().roundTrip);
    }

    EXPECT_LT(longest, 0.35);
    EXPECT_GT(static_cast<double>(secondReceived.size()), 0.85 * 60.0 * kBandwidth / 1000.0);
}

// A full line that drops packets at once instead of holding them gets hardly more than it carries, although an app sends twice as much.
TEST_F(UdpConnectionTest, SendsHardlyMoreThanAFullLineWithoutAQueueCarries) {
    restart({.delay = 0.05, .bandwidth = kBandwidth, .queue = 0.02});
    streamFor(10.0, 250.0, 1000);
    const std::size_t taken = forward.taken;
    const std::size_t lost = forward.lost;
    secondReceived.clear();
    streamFor(60.0, 250.0, 1000);
    EXPECT_LT(static_cast<double>(forward.lost - lost), 0.3 * static_cast<double>(forward.taken - taken));
    EXPECT_GT(static_cast<double>(secondReceived.size()), 0.85 * 60.0 * kBandwidth / 1000.0);
}

// Many packets that arrive in one frame are all acknowledged, so a network that loses nothing shows no loss and a large message sends no piece twice.
TEST_F(UdpConnectionTest, AcknowledgesEveryPacketOfALargeMessage) {
    const std::string payload = makeMessage('o', 0, kMaxMessageSize);
    for (int message = 0; message < 40; ++message) {
        first.send(Peer::Channel::ReliableOrdered, bytesOf(payload));
        runFor(0.1);
    }

    ASSERT_TRUE(stepUntil([&] { return secondReceived.size() == 40; }, 10.0));
    EXPECT_EQ(first.getStats().loss, 0.0F);
    EXPECT_GT(first.getCongestionWindow(), 64.0 * UdpProtocol::kMaxPacketSize);
}

// Two idle sides keep each other from timing out with their acknowledgements, and a side whose packets stop arriving falls silent.
TEST_F(UdpConnectionTest, KeepsAnIdleConnectionAliveAndFallsSilentWhenTheNetworkDrops) {
    ASSERT_FALSE(stepUntil([&] { return first.getSilence(now) > 2.0 * UdpConnection::kKeepAlive; }, 10.0));

    setNetwork({.loss = 1.0});
    ASSERT_TRUE(stepUntil([&] { return first.getSilence(now) > 5.0; }, 10.0));
    EXPECT_GT(second.getSilence(now), 5.0);
}

// A packet whose pieces break the form throws after the pieces before the break, and a packet that arrives twice delivers nothing the second time.
TEST_F(UdpConnectionTest, RefusesAPacketThatBreaksTheForm) {
    core::ByteWriter packet;
    packet.writeInteger(static_cast<std::uint8_t>(UdpProtocol::Kind::Data));
    packet.writeInteger(std::uint64_t{1});
    packet.writeInteger(std::uint16_t{0});
    packet.writeInteger(std::uint16_t{0xFFFF});
    packet.writeInteger(std::uint32_t{0});
    packet.writeInteger(std::uint8_t{2});
    packet.writeVarint(5);
    packet.writeBytes(bytesOf("Hello"));
    packet.writeInteger(std::uint8_t{3});

    std::vector<std::string> delivered;
    const auto deliver = [&delivered](Peer::Channel, std::span<const std::byte> data) { delivered.push_back(textOf(data)); };
    EXPECT_THROW(second.read(packet.getBytes(), 0.0, deliver), std::invalid_argument);
    EXPECT_EQ(delivered, (std::vector<std::string>{"Hello"}));

    EXPECT_NO_THROW(second.read(packet.getBytes(), 0.0, deliver));
    EXPECT_EQ(delivered.size(), 1U);

    const std::span<const std::byte> cut = packet.getBytes().first(UdpProtocol::kDataHeaderSize - 1);
    EXPECT_THROW(second.read(cut, 0.0, deliver), std::invalid_argument);
}

// Once its buffers have grown, a frame that sends, writes and reads small messages on every channel allocates nothing.
TEST_F(UdpConnectionTest, SendsAndReadsWithoutAllocatingOnceWarm) {
    const std::vector<std::byte> state = bytesOf("Position and velocity.");
    std::vector<std::byte> carried;
    std::size_t deliveries = 0;
    const auto deliver = [&deliveries](Peer::Channel, std::span<const std::byte>) { ++deliveries; };
    // clang-format off
    const auto frame = [&] {
        now += kStep;
        first.send(Peer::Channel::ReliableOrdered, state);
        first.send(Peer::Channel::ReliableUnordered, state);
        first.send(Peer::Channel::Unreliable, state);
        first.write(now, [&](std::span<const std::byte> bytes) {
            carried.assign(bytes.begin(), bytes.end());
            second.read(carried, now, deliver);
        });
        second.write(now, [&](std::span<const std::byte> bytes) {
            carried.assign(bytes.begin(), bytes.end());
            first.read(carried, now, deliver);
        });
    };
    // clang-format on

    for (int warm = 0; warm < 100; ++warm) {
        frame();
    }

    const std::size_t before = deliveries;
    const test::AllocationTracker tracker;
    for (int measured = 0; measured < 100; ++measured) {
        frame();
    }

    EXPECT_EQ(tracker.getAllocations(), 0U);
    EXPECT_EQ(deliveries - before, 300U);
}

} // namespace haylen::net
