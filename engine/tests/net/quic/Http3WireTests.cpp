#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include "net/quic/Http3Wire.hpp"
#include "net/quic/QuicVarint.hpp"

namespace haylen::net {

// The frames and the settings of HTTP/3 come from the other side of a connection, so every reader checks them before a connection trusts them, and the settings pick the draft of WebTransport that both sides speak.
class Http3WireTest : public ::testing::Test {
  protected:
    static std::vector<std::byte> bytesOf(std::initializer_list<unsigned> values) {
        std::vector<std::byte> bytes;
        for (const unsigned value : values) {
            bytes.push_back(static_cast<std::byte>(value));
        }
        return bytes;
    }

    static std::vector<std::byte> settingsOf(std::initializer_list<std::pair<std::uint64_t, std::uint64_t>> settings) {
        std::vector<std::byte> payload;
        for (const auto& [id, value] : settings) {
            QuicVarint::write(payload, id);
            QuicVarint::write(payload, value);
        }
        return payload;
    }

    static Http3Wire::Error::Problem problemOfSettings(const std::vector<std::byte>& payload) {
        try {
            static_cast<void>(Http3Wire::readSettings(payload));
        } catch (const Http3Wire::Error& error) {
            return error.getProblem();
        }
        ADD_FAILURE() << "The settings were read.";
        return Http3Wire::Error::Problem::Frame;
    }
};

TEST_F(Http3WireTest, TheSettingsOfTheEngineReadBackWithTheMarkersOfEveryDraft) {
    Http3Wire::Settings settings;
    settings.maxFieldSectionSize = 16384;
    settings.enableConnectProtocol = true;
    settings.datagrams = true;
    settings.webTransportEnabled = true;
    settings.webTransportMaxSessions = 1;
    settings.enableWebTransport = true;
    settings.webTransportMaxStreamsUnidirectional = 100;
    settings.webTransportMaxStreamsBidirectional = 100;
    settings.webTransportMaxData = 1048576;
    std::vector<std::byte> written;
    Http3Wire::writeSettings(written, settings);

    Http3Wire::FrameReader reader(4096);
    reader.append(written);
    Http3Wire::Frame frame;
    ASSERT_TRUE(reader.next(frame));
    EXPECT_EQ(frame.type, Http3Wire::kSettingsFrame);

    const Http3Wire::Settings read = Http3Wire::readSettings(frame.payload);
    EXPECT_EQ(read.maxFieldSectionSize, std::optional<std::uint64_t>(16384));
    EXPECT_TRUE(read.enableConnectProtocol);
    EXPECT_TRUE(read.datagrams);
    EXPECT_TRUE(read.webTransportEnabled);
    EXPECT_EQ(read.webTransportMaxSessions, 1U);
    EXPECT_TRUE(read.enableWebTransport);
    EXPECT_EQ(read.webTransportMaxStreamsUnidirectional, 100U);
    EXPECT_EQ(read.webTransportMaxStreamsBidirectional, 100U);
    EXPECT_EQ(read.webTransportMaxData, 1048576U);
    EXPECT_EQ(read.qpackMaxTableCapacity, 0U);
}

TEST_F(Http3WireTest, IgnoresUnknownSettingsAndRefusesRepeatedOnesThoseOfHttp2AndFlagsPastOne) {
    const Http3Wire::Settings read = Http3Wire::readSettings(settingsOf({{0x1F * 7 + 0x21, 9}, {Http3Wire::kQpackMaxTableCapacity, 4096}}));
    EXPECT_EQ(read.qpackMaxTableCapacity, 4096U);

    EXPECT_EQ(problemOfSettings(settingsOf({{Http3Wire::kH3Datagram, 1}, {Http3Wire::kH3Datagram, 1}})), Http3Wire::Error::Problem::Settings);
    EXPECT_EQ(problemOfSettings(settingsOf({{0x04, 65535}})), Http3Wire::Error::Problem::Settings);
    EXPECT_EQ(problemOfSettings(settingsOf({{Http3Wire::kEnableConnectProtocol, 2}})), Http3Wire::Error::Problem::Settings);
    EXPECT_EQ(problemOfSettings(bytesOf({0x33})), Http3Wire::Error::Problem::Frame);
}

TEST_F(Http3WireTest, FindsFramesInPiecesAndRefusesTypesOfHttp2AndFramesPastTheLargest) {
    std::vector<std::byte> stream;
    Http3Wire::writeFrame(stream, Http3Wire::kHeadersFrame, bytesOf({1, 2, 3}));
    Http3Wire::writeGoaway(stream, 8);

    Http3Wire::FrameReader reader(64);
    Http3Wire::Frame frame;
    std::vector<std::uint64_t> types;
    for (const std::byte byte : stream) {
        reader.append(std::span(&byte, 1));
        while (reader.next(frame)) {
            types.push_back(frame.type);
            if (frame.type == Http3Wire::kGoawayFrame) {
                EXPECT_EQ(Http3Wire::readGoaway(frame.payload), 8U);
            }
        }
    }
    EXPECT_EQ(types, (std::vector<std::uint64_t>{Http3Wire::kHeadersFrame, Http3Wire::kGoawayFrame}));

    Http3Wire::FrameReader reserved(64);
    reserved.append(bytesOf({0x06, 0x00}));
    EXPECT_THROW(static_cast<void>(reserved.next(frame)), Http3Wire::Error);

    Http3Wire::FrameReader large(64);
    large.append(bytesOf({0x00, 0x40, 0x41}));
    try {
        static_cast<void>(large.next(frame));
        ADD_FAILURE() << "The frame was read.";
    } catch (const Http3Wire::Error& error) {
        EXPECT_EQ(error.getCode(), Http3Wire::kExcessiveLoad);
    }

    EXPECT_THROW(static_cast<void>(Http3Wire::readGoaway(bytesOf({0x08, 0x00}))), Http3Wire::Error);
}

TEST_F(Http3WireTest, PicksTheNewestDraftThatBothSidesSpeak) {
    Http3Wire::Settings peer;
    peer.enableConnectProtocol = true;
    peer.datagrams = true;
    EXPECT_EQ(Http3Wire::chooseDraft(peer, true), std::nullopt);

    peer.enableWebTransport = true;
    EXPECT_EQ(Http3Wire::chooseDraft(peer, true), Http3Wire::Draft::Draft02);

    peer.webTransportMaxSessions = 4;
    EXPECT_EQ(Http3Wire::chooseDraft(peer, true), Http3Wire::Draft::Draft07);

    peer.webTransportEnabled = true;
    EXPECT_EQ(Http3Wire::chooseDraft(peer, false), Http3Wire::Draft::Draft07);
    EXPECT_EQ(Http3Wire::chooseDraft(peer, true), Http3Wire::Draft::Draft17);

    peer.datagrams = false;
    EXPECT_EQ(Http3Wire::chooseDraft(peer, true), std::nullopt);
}

} // namespace haylen::net
