#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/net/MessageFraming.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::net {

class MessageFramingTest : public ::testing::Test {
  public:
    static std::vector<std::byte> toBytes(std::string_view text) {
        const auto view = std::as_bytes(std::span(text.data(), text.size()));
        return {view.begin(), view.end()};
    }

    static std::string toText(std::span<const std::byte> data) {
        return {reinterpret_cast<const char*>(data.data()), data.size()};
    }

    static std::vector<std::byte> fromValues(std::initializer_list<std::uint8_t> values) {
        std::vector<std::byte> bytes;
        for (const std::uint8_t value : values) {
            bytes.push_back(static_cast<std::byte>(value));
        }

        return bytes;
    }

    // The problem of the error that reading every message of the bytes throws, which fails the test when the bytes read without one.
    static MessageFraming::Error::Problem readProblem(const std::vector<std::byte>& bytes, std::uint64_t maxMessageSize) {
        MessageFraming::StreamReader reader(maxMessageSize);
        reader.append(bytes);
        MessageFraming::Message message;
        try {
            while (reader.next(message)) {}
        } catch (const MessageFraming::Error& error) {
            return error.getProblem();
        }

        ADD_FAILURE() << "The bytes read without an error.";
        return MessageFraming::Error::Problem::Length;
    }
};

TEST_F(MessageFramingTest, FindsTheMessagesOfAStreamInPiecesOfAnySize) {
    const std::string large(300, 'x');
    std::vector<std::byte> stream;
    MessageFraming::writeStream(stream, Peer::Channel::ReliableOrdered, toBytes("Move left."));
    MessageFraming::writeStream(stream, Peer::Channel::ReliableUnordered, toBytes(large));
    MessageFraming::writeStream(stream, Peer::Channel::Unreliable, {});
    EXPECT_EQ(stream[12], std::byte{0xAC});
    EXPECT_EQ(stream[13], std::byte{0x02});

    MessageFraming::StreamReader reader(1024);
    std::vector<std::string> texts;
    std::vector<Peer::Channel> channels;
    MessageFraming::Message message;
    for (const std::byte value : stream) {
        reader.append(std::span(&value, 1));
        while (reader.next(message)) {
            texts.push_back(toText(message.data));
            channels.push_back(message.channel);
        }
    }

    EXPECT_EQ(texts, (std::vector<std::string>{"Move left.", large, ""}));
    EXPECT_EQ(channels, (std::vector<Peer::Channel>{Peer::Channel::ReliableOrdered, Peer::Channel::ReliableUnordered, Peer::Channel::Unreliable}));
    EXPECT_FALSE(reader.next(message));
}

TEST_F(MessageFramingTest, RefusesBrokenLengthsLargeMessagesAndUnknownChannelsOfAStream) {
    EXPECT_EQ(readProblem(fromValues({0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x00}), 64), MessageFraming::Error::Problem::Length);
    EXPECT_EQ(readProblem(fromValues({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x02}), 64), MessageFraming::Error::Problem::Length);
    EXPECT_EQ(readProblem(fromValues({0x80, 0x01}), 64), MessageFraming::Error::Problem::Size);
    EXPECT_EQ(readProblem(fromValues({0x01, 0x03, 0x41}), 64), MessageFraming::Error::Problem::Channel);

    MessageFraming::StreamReader reader(64);
    reader.append(fromValues({0xC1, 0x00}));
    MessageFraming::Message message;
    try {
        static_cast<void>(reader.next(message));
        ADD_FAILURE() << "A length of 65 bytes read.";
    } catch (const MessageFraming::Error& error) {
        EXPECT_STREQ(error.what(), "The connection carried a message of 65 bytes, larger than the 64 bytes that it takes.");
    }
}

TEST_F(MessageFramingTest, ReadsAPacketAsAChannelByteAndItsMessage) {
    std::vector<std::byte> packet;
    MessageFraming::writePacket(packet, Peer::Channel::Unreliable, toBytes("State."));
    const MessageFraming::Message message = MessageFraming::readPacket(packet, 6);
    EXPECT_EQ(message.channel, Peer::Channel::Unreliable);
    EXPECT_EQ(toText(message.data), "State.");

    EXPECT_THROW(static_cast<void>(MessageFraming::readPacket(packet, 5)), MessageFraming::Error);
    EXPECT_THROW(static_cast<void>(MessageFraming::readPacket({}, 6)), MessageFraming::Error);
    EXPECT_THROW(static_cast<void>(MessageFraming::readPacket(fromValues({0x07, 0x41}), 6)), MessageFraming::Error);
    try {
        static_cast<void>(MessageFraming::readPacket(fromValues({0x07}), 6));
        ADD_FAILURE() << "A packet of an unknown channel read.";
    } catch (const MessageFraming::Error& error) {
        EXPECT_EQ(error.getProblem(), MessageFraming::Error::Problem::Channel);
        EXPECT_STREQ(error.what(), "The connection carried a message that is damaged or was not made by this version of Haylen.");
    }
}

TEST_F(MessageFramingTest, WritesAndReadsAStreamWithoutAllocatingOnceWarm) {
    const std::vector<std::byte> data = toBytes(std::string(200, 'y'));
    std::vector<std::byte> stream;
    MessageFraming::StreamReader reader(256);
    MessageFraming::Message message;
    // clang-format off
    const auto exchange = [&] {
        stream.clear();
        MessageFraming::writeStream(stream, Peer::Channel::ReliableOrdered, data);
        MessageFraming::writeStream(stream, Peer::Channel::ReliableOrdered, data);
        reader.append(std::span(stream).first(150));
        reader.append(std::span(stream).subspan(150));
        std::size_t count = 0;
        while (reader.next(message)) {
            ++count;
        }

        return count;
    };
    // clang-format on
    EXPECT_EQ(exchange(), 2U);

    const test::AllocationTracker tracker;
    const std::size_t count = exchange();
    EXPECT_EQ(tracker.getAllocations(), 0U);
    EXPECT_EQ(count, 2U);
}

} // namespace haylen::net
