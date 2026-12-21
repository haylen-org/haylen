#include <gtest/gtest.h>

#include "runtime/linux/TimeZoneReader.hpp"

namespace haylen::platform::linux {

TEST(LinuxTimeZoneReaderTest, NamesTheTimeZoneFromTzOrTheLocalTimeLink) {
    EXPECT_EQ(TimeZoneReader::read("", "/usr/share/zoneinfo/America/Sao_Paulo"), "America/Sao_Paulo");
    EXPECT_EQ(TimeZoneReader::read("", "../usr/share/zoneinfo/Etc/UTC"), "Etc/UTC");
    EXPECT_EQ(TimeZoneReader::read("", ""), "");
    EXPECT_EQ(TimeZoneReader::read("Europe/Berlin", "/usr/share/zoneinfo/Etc/UTC"), "Europe/Berlin");
    EXPECT_EQ(TimeZoneReader::read(":Asia/Tokyo", ""), "Asia/Tokyo");
    EXPECT_EQ(TimeZoneReader::read(":/usr/share/zoneinfo/Etc/GMT+3", ""), "Etc/GMT+3");
    EXPECT_EQ(TimeZoneReader::read("CET-1CEST,M3.5.0,M10.5.0/3", "/usr/share/zoneinfo/Etc/UTC"), "");
    EXPECT_EQ(TimeZoneReader::read("/etc/custom-zone", ""), "");
}

} // namespace haylen::platform::linux
