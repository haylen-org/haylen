#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "net/quic/QuicAddress.hpp"

namespace haylen::net {

// The addresses come from the text of the sender of a datagram and of a name that resolved, which name the ends of the paths of QUIC.
class QuicAddressTest : public ::testing::Test {};

TEST_F(QuicAddressTest, ReadsAnIpv4Address) {
    const std::optional<QuicAddress> address = QuicAddress::parse("192.168.0.2");
    ASSERT_TRUE(address.has_value());
    EXPECT_EQ(address->family, QuicAddress::Family::V4);
    EXPECT_EQ(address->bytes[0], 192U);
    EXPECT_EQ(address->bytes[3], 2U);
    EXPECT_EQ(address->toText(), "192.168.0.2");
}

TEST_F(QuicAddressTest, ReadsTheShortAndTheLongFormsOfAnIpv6Address) {
    const std::optional<QuicAddress> loopback = QuicAddress::parse("::1");
    ASSERT_TRUE(loopback.has_value());
    EXPECT_EQ(loopback->family, QuicAddress::Family::V6);
    EXPECT_EQ(loopback->bytes[15], 1U);
    EXPECT_EQ(QuicAddress::parse("0:0:0:0:0:0:0:1"), loopback);
    EXPECT_EQ(QuicAddress::parse("fe80::1%en0"), QuicAddress::parse("fe80::1"));

    const std::optional<QuicAddress> mapped = QuicAddress::parse("::ffff:10.0.0.1");
    ASSERT_TRUE(mapped.has_value());
    EXPECT_EQ(mapped->bytes[10], 0xFFU);
    EXPECT_EQ(mapped->bytes[12], 10U);
    EXPECT_EQ(QuicAddress::parse(mapped->toText()), mapped);
}

TEST_F(QuicAddressTest, AnswersNoneForANameOrABrokenAddress) {
    for (const std::string_view text : {"", "localhost", "play.example.com", "256.0.0.1", "1.2.3", "1.2.3.4.5", "1::2::3", "12345::", "1:2:3:4:5:6:7:8:9", ":"}) {
        EXPECT_FALSE(QuicAddress::parse(text).has_value()) << text;
    }
}

} // namespace haylen::net
