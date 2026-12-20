#include <gtest/gtest.h>

#include "platform/linux/LinuxTimeZoneReader.hpp"

namespace haylen::platform {

TEST(LinuxTimeZoneReaderTest, NamesTheTimeZoneFromTzOrTheLocalTimeLink) {
    EXPECT_EQ(LinuxTimeZoneReader::read("", "/usr/share/zoneinfo/America/Sao_Paulo"), "America/Sao_Paulo");
    EXPECT_EQ(LinuxTimeZoneReader::read("", "../usr/share/zoneinfo/Etc/UTC"), "Etc/UTC");
    EXPECT_EQ(LinuxTimeZoneReader::read("", ""), "");
    EXPECT_EQ(LinuxTimeZoneReader::read("Europe/Berlin", "/usr/share/zoneinfo/Etc/UTC"), "Europe/Berlin");
    EXPECT_EQ(LinuxTimeZoneReader::read(":Asia/Tokyo", ""), "Asia/Tokyo");
    EXPECT_EQ(LinuxTimeZoneReader::read(":/usr/share/zoneinfo/Etc/GMT+3", ""), "Etc/GMT+3");
    EXPECT_EQ(LinuxTimeZoneReader::read("CET-1CEST,M3.5.0,M10.5.0/3", "/usr/share/zoneinfo/Etc/UTC"), "");
    EXPECT_EQ(LinuxTimeZoneReader::read("/etc/custom-zone", ""), "");
}

} // namespace haylen::platform
