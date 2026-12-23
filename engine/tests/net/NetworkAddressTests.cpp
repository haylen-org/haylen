#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "net/NetworkAddress.hpp"

namespace haylen::net {

// The addresses come from the text of the sender of a datagram and of a name that resolved, which name the ends of the paths of QUIC.
class NetworkAddressTest : public ::testing::Test {};

TEST_F(NetworkAddressTest, ReadsAnIpv4Address) {
    const std::optional<NetworkAddress> address = NetworkAddress::parse("192.168.0.2");
    ASSERT_TRUE(address.has_value());
    EXPECT_EQ(address->family, NetworkAddress::Family::V4);
    EXPECT_EQ(address->bytes[0], 192U);
    EXPECT_EQ(address->bytes[3], 2U);
    EXPECT_EQ(address->toText(), "192.168.0.2");
}

TEST_F(NetworkAddressTest, ReadsTheShortAndTheLongFormsOfAnIpv6Address) {
    const std::optional<NetworkAddress> loopback = NetworkAddress::parse("::1");
    ASSERT_TRUE(loopback.has_value());
    EXPECT_EQ(loopback->family, NetworkAddress::Family::V6);
    EXPECT_EQ(loopback->bytes[15], 1U);
    EXPECT_EQ(NetworkAddress::parse("0:0:0:0:0:0:0:1"), loopback);
    EXPECT_EQ(NetworkAddress::parse("fe80::1%en0"), NetworkAddress::parse("fe80::1"));

    const std::optional<NetworkAddress> mapped = NetworkAddress::parse("::ffff:10.0.0.1");
    ASSERT_TRUE(mapped.has_value());
    EXPECT_EQ(mapped->bytes[10], 0xFFU);
    EXPECT_EQ(mapped->bytes[12], 10U);
    EXPECT_EQ(NetworkAddress::parse(mapped->toText()), mapped);
}

TEST_F(NetworkAddressTest, AnswersNoneForANameOrABrokenAddress) {
    for (const std::string_view text : {"", "localhost", "play.example.com", "256.0.0.1", "1.2.3", "1.2.3.4.5", "1::2::3", "12345::", "1:2:3:4:5:6:7:8:9", ":"}) {
        EXPECT_FALSE(NetworkAddress::parse(text).has_value()) << text;
    }
}

} // namespace haylen::net
