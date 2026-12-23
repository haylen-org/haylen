#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/core/ByteWriter.hpp"
#include "net/UdpProtocol.hpp"

namespace haylen::net {

// The readers of the packets of a UDP session take bytes from anyone on the network, so every packet that breaks the form, such as one cut short, answers nothing.
class UdpProtocolTest : public ::testing::Test {
  protected:
    [[nodiscard]] static UdpProtocol::Key makeKey(std::uint8_t first) {
        UdpProtocol::Key key{};
        for (std::size_t index = 0; index < key.size(); ++index) {
            key[index] = static_cast<std::uint8_t>(first + index);
        }

        return key;
    }

    [[nodiscard]] static std::vector<std::byte> copyOf(const core::ByteWriter& writer) {
        const std::span<const std::byte> bytes = writer.getBytes();
        return {bytes.begin(), bytes.end()};
    }

    [[nodiscard]] static std::vector<std::byte> makeHello(std::span<const std::byte> token) {
        core::ByteWriter writer;
        UdpProtocol::Hello hello{.version = UdpProtocol::kVersion, .ephemeral = makeKey(1), .flags = UdpProtocol::kStaticKeyFlag, .cookie = makeKey(40), .resume = 77};
        hello.proof[0] = 9;
        hello.token = token;
        UdpProtocol::writeHello(writer, hello);
        return copyOf(writer);
    }
};

TEST_F(UdpProtocolTest, ReadsThePacketsItWrites) {
    const std::vector<std::byte> token{std::byte{1}, std::byte{2}, std::byte{3}};
    const std::vector<std::byte> helloBytes = makeHello(token);
    ASSERT_EQ(helloBytes.size(), UdpProtocol::kMaxPacketSize);
    const std::optional<UdpProtocol::Hello> hello = UdpProtocol::readHello(helloBytes);
    ASSERT_TRUE(hello.has_value());
    EXPECT_EQ(hello->ephemeral, makeKey(1));
    EXPECT_EQ(hello->flags, UdpProtocol::kStaticKeyFlag);
    EXPECT_EQ(hello->cookie, makeKey(40));
    EXPECT_EQ(hello->resume, 77U);
    EXPECT_EQ(hello->proof[0], 9);
    EXPECT_EQ(std::vector<std::byte>(hello->token.begin(), hello->token.end()), token);

    core::ByteWriter writer;
    UdpProtocol::writeChallenge(writer, {.ephemeral = makeKey(1), .cookie = makeKey(2)});
    const std::optional<UdpProtocol::Challenge> challenge = UdpProtocol::readChallenge(writer.getBytes());
    ASSERT_TRUE(challenge.has_value());
    EXPECT_EQ(challenge->cookie, makeKey(2));

    writer.clear();
    UdpProtocol::writeRefuse(writer, {.ephemeral = makeKey(1), .reason = UdpProtocol::Refusal::UsedToken});
    const std::optional<UdpProtocol::Refuse> refuse = UdpProtocol::readRefuse(writer.getBytes());
    ASSERT_TRUE(refuse.has_value());
    EXPECT_EQ(refuse->reason, UdpProtocol::Refusal::UsedToken);

    writer.clear();
    UdpProtocol::writeWelcome(writer, {.connection = 5, .player = 2, .server = 1, .maxMessageSize = 1000});
    const std::optional<UdpProtocol::Welcome> welcome = UdpProtocol::readWelcome(writer.getBytes());
    ASSERT_TRUE(welcome.has_value());
    EXPECT_EQ(welcome->connection, 5U);
    EXPECT_EQ(welcome->maxMessageSize, 1000U);

    const std::vector<std::byte> sealed(UdpProtocol::kWelcomeSize + UdpProtocol::kTagSize, std::byte{7});
    writer.clear();
    UdpProtocol::writeAccept(writer, {.ephemeral = makeKey(1), .serverEphemeral = makeKey(3), .sealed = sealed});
    const std::optional<UdpProtocol::Accept> accept = UdpProtocol::readAccept(writer.getBytes());
    ASSERT_TRUE(accept.has_value());
    EXPECT_EQ(accept->serverEphemeral, makeKey(3));
    EXPECT_EQ(accept->sealed.size(), sealed.size());

    writer.clear();
    UdpProtocol::writeSealedHeader(writer, {.kind = UdpProtocol::Kind::Disconnect, .connection = 11, .counter = 12});
    writer.writeBytes(std::vector<std::byte>(UdpProtocol::kTagSize));
    const std::optional<UdpProtocol::Sealed> header = UdpProtocol::readSealedHeader(writer.getBytes());
    ASSERT_TRUE(header.has_value());
    EXPECT_EQ(header->kind, UdpProtocol::Kind::Disconnect);
    EXPECT_EQ(header->counter, 12U);
}

// Every packet cut short answers nothing, and so does a hello that does not fill the largest packet, which would let a server answer more bytes than it received.
TEST_F(UdpProtocolTest, RefusesPacketsThatBreakTheForm) {
    const std::vector<std::byte> hello = makeHello({});
    for (std::size_t size = 0; size < hello.size(); ++size) {
        EXPECT_FALSE(UdpProtocol::readHello(std::span(hello).first(size)).has_value()) << size;
    }

    std::vector<std::byte> wrongMagic = hello;
    wrongMagic[1] = std::byte{0};
    EXPECT_FALSE(UdpProtocol::readHello(wrongMagic).has_value());

    std::vector<std::byte> longToken = hello;
    longToken[UdpProtocol::kHelloHeaderSize - 2] = std::byte{0xFF};
    longToken[UdpProtocol::kHelloHeaderSize - 1] = std::byte{0xFF};
    EXPECT_FALSE(UdpProtocol::readHello(longToken).has_value());

    core::ByteWriter writer;
    UdpProtocol::writeRefuse(writer, {.ephemeral = makeKey(1), .reason = UdpProtocol::Refusal::Full});
    std::vector<std::byte> refuse = copyOf(writer);
    for (const int reason : {0, 10, 255}) {
        refuse.back() = static_cast<std::byte>(reason);
        EXPECT_FALSE(UdpProtocol::readRefuse(refuse).has_value()) << reason;
    }

    EXPECT_FALSE(UdpProtocol::readRefuse(std::span(refuse).first(refuse.size() - 1)).has_value());
    EXPECT_FALSE(UdpProtocol::readChallenge(std::span(refuse).first(refuse.size() - 1)).has_value());
    EXPECT_FALSE(UdpProtocol::readAccept(hello).has_value());
    EXPECT_FALSE(UdpProtocol::readWelcome(std::span(hello).first(UdpProtocol::kWelcomeSize - 1)).has_value());

    writer.clear();
    UdpProtocol::writeSealedHeader(writer, {.kind = UdpProtocol::Kind::Data, .connection = 1, .counter = 1});
    EXPECT_FALSE(UdpProtocol::readSealedHeader(writer.getBytes()).has_value());
    EXPECT_FALSE(UdpProtocol::readSealedHeader(hello).has_value());

    for (const int kind : {0, 8, 255}) {
        const std::byte packet = static_cast<std::byte>(kind);
        EXPECT_FALSE(UdpProtocol::readKind(std::span(&packet, 1)).has_value()) << kind;
    }
}

// A hello of another version answers its version and its ephemeral key alone, so a server refuses it with the key that its client waits for.
TEST_F(UdpProtocolTest, ReadsTheVersionOfAHelloOfAnotherVersion) {
    std::vector<std::byte> hello = makeHello({});
    hello[5] = std::byte{UdpProtocol::kVersion + 1};
    hello.resize(38);
    const std::optional<UdpProtocol::Hello> read = UdpProtocol::readHello(hello);
    ASSERT_TRUE(read.has_value());
    EXPECT_EQ(read->version, UdpProtocol::kVersion + 1);
    EXPECT_EQ(read->ephemeral, makeKey(1));
}

} // namespace haylen::net
