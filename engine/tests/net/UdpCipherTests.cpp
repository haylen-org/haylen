#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/core/ByteWriter.hpp"
#include "net/UdpCipher.hpp"
#include "net/UdpHandshake.hpp"
#include "net/UdpProtocol.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::net {

// Two ciphers of the two sides of one connection, whose sealed packets the test carries by hand, so it can change, copy and reorder them.
class UdpCipherTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<std::byte> makePacket(const std::string& text) {
        core::ByteWriter writer;
        writer.writeInteger(static_cast<std::uint8_t>(UdpProtocol::Kind::Data));
        writer.writeInteger(std::uint64_t{99});
        writer.writeBytes(std::as_bytes(std::span(text)));
        const std::span<const std::byte> bytes = writer.getBytes();
        return {bytes.begin(), bytes.end()};
    }

    [[nodiscard]] std::vector<std::byte> seal(const std::string& text) {
        const std::span<const std::byte> sealed = sender.seal(makePacket(text));
        return {sealed.begin(), sealed.end()};
    }

    [[nodiscard]] std::optional<UdpCipher::Opened> open(std::span<const std::byte> packet) {
        const std::optional<UdpProtocol::Sealed> header = UdpProtocol::readSealedHeader(packet);
        if (!header) {
            return std::nullopt;
        }

        return receiver.open(*header, packet);
    }

    UdpHandshake::Key first = UdpHandshake::makeRandomKey();
    UdpHandshake::Key second = UdpHandshake::makeRandomKey();
    UdpCipher sender{first, second};
    UdpCipher receiver{second, first};
};

TEST_F(UdpCipherTest, OpensWhatTheOtherSideSealed) {
    const std::vector<std::byte> packet = seal("Hello.");
    const std::optional<UdpCipher::Opened> opened = open(packet);
    ASSERT_TRUE(opened.has_value());
    EXPECT_EQ(std::vector<std::byte>(opened->packet.begin(), opened->packet.end()), makePacket("Hello."));
    EXPECT_TRUE(opened->newest);
    EXPECT_EQ(packet.size(), makePacket("Hello.").size() + UdpProtocol::kSealedHeaderSize - UdpProtocol::kConnectionHeaderSize + UdpProtocol::kTagSize);
}

// A packet whose bytes someone changed, in its header or in its body, opens never, and neither does a packet that its own side sealed.
TEST_F(UdpCipherTest, RefusesAChangedPacket) {
    const std::vector<std::byte> packet = seal("Hello.");
    for (std::size_t index = 0; index < packet.size(); ++index) {
        std::vector<std::byte> changed = packet;
        changed[index] ^= std::byte{0x40};
        EXPECT_FALSE(open(changed).has_value()) << index;
    }

    const std::optional<UdpProtocol::Sealed> header = UdpProtocol::readSealedHeader(packet);
    ASSERT_TRUE(header.has_value());
    EXPECT_FALSE(sender.open(*header, packet).has_value());
    EXPECT_TRUE(open(packet).has_value());
}

// A copy of a packet opens never, a packet that the network reordered opens once within the window, and a packet older than the window opens never.
TEST_F(UdpCipherTest, OpensEveryCounterOnce) {
    std::vector<std::vector<std::byte>> packets;
    for (std::uint64_t index = 0; index < UdpCipher::kReplayWindow + 10; ++index) {
        packets.push_back(seal("Packet."));
    }

    ASSERT_TRUE(open(packets[5]).has_value());
    EXPECT_FALSE(open(packets[5]).has_value());

    const std::optional<UdpCipher::Opened> reordered = open(packets[2]);
    ASSERT_TRUE(reordered.has_value());
    EXPECT_FALSE(reordered->newest);
    EXPECT_FALSE(open(packets[2]).has_value());

    ASSERT_TRUE(open(packets.back()).has_value());
    EXPECT_FALSE(open(packets[3]).has_value());
    EXPECT_TRUE(open(packets[packets.size() - 2]).has_value());
}

// Once its buffers have grown, a connection seals and opens its packets without allocating.
TEST_F(UdpCipherTest, SealsAndOpensWithoutAllocating) {
    const std::vector<std::byte> packet = makePacket(std::string(1000, 'x'));
    static_cast<void>(open(sender.seal(packet)));

    test::AllocationTracker tracker;
    for (int index = 0; index < 10; ++index) {
        const std::span<const std::byte> sealed = sender.seal(packet);
        EXPECT_TRUE(open(sealed).has_value());
    }

    EXPECT_EQ(tracker.getAllocations(), 0U);
}

} // namespace haylen::net
