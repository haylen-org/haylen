#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "net/quic/QuicVarint.hpp"
#include "net/quic/WebTransportWire.hpp"

namespace haylen::net {

// The wire of WebTransport over HTTP/3 reads what the other side sends as hostile bytes, so every header, datagram and capsule is checked before a session trusts it.
class WebTransportWireTest : public ::testing::Test {
  protected:
    static std::vector<std::byte> bytesOf(std::initializer_list<unsigned> values) {
        std::vector<std::byte> bytes;
        for (const unsigned value : values) {
            bytes.push_back(static_cast<std::byte>(value));
        }
        return bytes;
    }
};

TEST_F(WebTransportWireTest, VarintsTakeTheSizeOfTheExamplesOfQuic) {
    for (const auto& [value, encoded] : std::vector<std::pair<std::uint64_t, std::vector<std::byte>>>{
             {37, bytesOf({0x25})},
             {15293, bytesOf({0x7B, 0xBD})},
             {494878333, bytesOf({0x9D, 0x7F, 0x3E, 0x7D})},
             {151288809941952652, bytesOf({0xC2, 0x19, 0x7C, 0x5E, 0xFF, 0x14, 0xE8, 0x8C})},
         }) {
        std::vector<std::byte> written;
        QuicVarint::write(written, value);
        EXPECT_EQ(written, encoded);

        std::uint64_t read = 0;
        EXPECT_EQ(QuicVarint::read(encoded, read), encoded.size());
        EXPECT_EQ(read, value);
        EXPECT_EQ(QuicVarint::read(std::span(encoded).first(encoded.size() - 1), read), 0U);
    }

    std::vector<std::byte> output;
    EXPECT_THROW(QuicVarint::write(output, QuicVarint::kMax + 1), std::invalid_argument);
}

TEST_F(WebTransportWireTest, StreamHeadersNameTheirSessionAndLeaveOtherStreamsToHttp3) {
    std::vector<std::byte> stream;
    WebTransportWire::writeStreamHeader(stream, WebTransportWire::StreamKind::Unidirectional, 8);
    stream.push_back(std::byte{0x2A});

    WebTransportWire::StreamHeader header;
    ASSERT_FALSE(WebTransportWire::readStreamHeader(std::span(stream).first(1), WebTransportWire::StreamKind::Unidirectional, header));
    ASSERT_TRUE(WebTransportWire::readStreamHeader(stream, WebTransportWire::StreamKind::Unidirectional, header));
    EXPECT_TRUE(header.webTransport);
    EXPECT_EQ(header.session, 8U);
    EXPECT_EQ(header.size, 3U);

    ASSERT_TRUE(WebTransportWire::readStreamHeader(bytesOf({0x02, 0x00}), WebTransportWire::StreamKind::Unidirectional, header));
    EXPECT_FALSE(header.webTransport);
    EXPECT_EQ(header.size, 0U);

    try {
        static_cast<void>(WebTransportWire::readStreamHeader(bytesOf({0x40, 0x41, 0x05}), WebTransportWire::StreamKind::Bidirectional, header));
        FAIL() << "A session that no client request can be was read.";
    } catch (const WebTransportWire::Error& error) {
        EXPECT_EQ(error.getProblem(), WebTransportWire::Error::Problem::Session);
    }
}

TEST_F(WebTransportWireTest, DatagramsCarryTheQuarterOfTheirSession) {
    const std::vector<std::byte> payload = bytesOf({1, 2, 3});
    std::vector<std::byte> datagram;
    WebTransportWire::writeDatagram(datagram, 400, payload);
    EXPECT_EQ(datagram.front(), std::byte{0x40});

    const WebTransportWire::Datagram read = WebTransportWire::readDatagram(datagram);
    EXPECT_EQ(read.session, 400U);
    EXPECT_EQ(std::vector<std::byte>(read.payload.begin(), read.payload.end()), payload);

    EXPECT_THROW(static_cast<void>(WebTransportWire::readDatagram({})), WebTransportWire::Error);
    EXPECT_THROW(static_cast<void>(WebTransportWire::readDatagram(bytesOf({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}))), WebTransportWire::Error);
}

TEST_F(WebTransportWireTest, CapsulesArriveInPiecesAndRefuseAPayloadLargerThanTheLargest) {
    // A capsule that the engine knows nothing of, such as the one that asks a session to drain.
    constexpr std::uint64_t kOtherCapsule = 0x78AE;
    std::vector<std::byte> stream;
    WebTransportWire::writeClose(stream, {.code = 0x01020304, .reason = "Bye."});
    WebTransportWire::writeCapsule(stream, kOtherCapsule, {});

    WebTransportWire::CapsuleReader reader(64);
    WebTransportWire::Capsule capsule;
    std::vector<std::uint64_t> types;
    for (const std::byte value : stream) {
        reader.append(std::span(&value, 1));
        while (reader.next(capsule)) {
            types.push_back(capsule.type);
            if (capsule.type == WebTransportWire::kCloseSessionCapsule) {
                const WebTransportWire::Close close = WebTransportWire::readClose(capsule.payload);
                EXPECT_EQ(close.code, 0x01020304U);
                EXPECT_EQ(close.reason, "Bye.");
            }
        }
    }
    EXPECT_EQ(types, (std::vector<std::uint64_t>{WebTransportWire::kCloseSessionCapsule, kOtherCapsule}));

    WebTransportWire::CapsuleReader small(4);
    small.append(bytesOf({0x00, 0x05}));
    try {
        static_cast<void>(small.next(capsule));
        FAIL() << "A capsule larger than the largest one was read.";
    } catch (const WebTransportWire::Error& error) {
        EXPECT_EQ(error.getProblem(), WebTransportWire::Error::Problem::CapsuleSize);
    }
}

TEST_F(WebTransportWireTest, AClosingReasonStopsAtTheLimitOnACharacterAndALongerOneIsRefused) {
    std::string reason(WebTransportWire::kMaxCloseReason - 1, 'a');
    reason += "\xC3\xA9";
    std::vector<std::byte> stream;
    WebTransportWire::writeClose(stream, {.code = 7, .reason = reason});

    WebTransportWire::CapsuleReader reader(2048);
    reader.append(stream);
    WebTransportWire::Capsule capsule;
    ASSERT_TRUE(reader.next(capsule));
    EXPECT_EQ(WebTransportWire::readClose(capsule.payload).reason, std::string(WebTransportWire::kMaxCloseReason - 1, 'a'));

    EXPECT_THROW(static_cast<void>(WebTransportWire::readClose(bytesOf({0, 0, 1}))), WebTransportWire::Error);
    const std::vector<std::byte> tooLong(4 + WebTransportWire::kMaxCloseReason + 1, std::byte{0x61});
    EXPECT_THROW(static_cast<void>(WebTransportWire::readClose(tooLong)), WebTransportWire::Error);
}

TEST_F(WebTransportWireTest, ApplicationErrorsMapIntoHttp3AroundTheGreasedCodes) {
    for (const std::uint32_t code : {0U, 1U, 0x1DU, 0x1EU, 0x1FU, 0x12345678U, 0xFFFFFFFFU}) {
        const std::uint64_t mapped = WebTransportWire::toHttp3Error(code);
        EXPECT_EQ(WebTransportWire::fromHttp3Error(mapped), code);
    }

    EXPECT_EQ(WebTransportWire::toHttp3Error(0xFFFFFFFFU), WebTransportWire::kLastApplicationError);
    EXPECT_EQ(WebTransportWire::fromHttp3Error(WebTransportWire::kFirstApplicationError - 1), std::nullopt);
    EXPECT_EQ(WebTransportWire::fromHttp3Error(WebTransportWire::kFirstApplicationError + 0x1E), std::nullopt);
}

} // namespace haylen::net
