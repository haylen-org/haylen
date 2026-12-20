#include <gtest/gtest.h>

#include <string>

#include "platform/linux/LinuxSystemReader.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::platform {

TEST(LinuxSystemReaderTest, NamesTheDistributionAndTheKernel) {
    const std::string ubuntu = "# The release of the distribution.\nNAME=\"Ubuntu\"\nVERSION_ID=\"24.04\"\nPRETTY_NAME=\"Ubuntu 24.04.1 LTS\"\nID=ubuntu\n";
    EXPECT_EQ(LinuxSystemReader::readOsVersion(ubuntu, "6.8.0-45-generic"), "Ubuntu 24.04.1 LTS (Linux 6.8.0-45-generic)");
    EXPECT_EQ(LinuxSystemReader::readOsVersion(ubuntu, ""), "Ubuntu 24.04.1 LTS");
    EXPECT_EQ(LinuxSystemReader::readOsVersion("NAME=Alpine\nVERSION_ID=3.20.3\n", "6.6.54"), "3.20.3 (Linux 6.6.54)");
    EXPECT_EQ(LinuxSystemReader::readOsVersion("", "6.6.54"), "Linux 6.6.54");

    // Double quotes escape their special characters, while single quotes keep every character.
    EXPECT_EQ(LinuxSystemReader::readOsVersion(R"(PRETTY_NAME="Tiny \"Island\" \\ OS")", ""), R"(Tiny "Island" \ OS)");
    EXPECT_EQ(LinuxSystemReader::readOsVersion(R"(PRETTY_NAME='Tiny \"Island\"')", ""), R"(Tiny \"Island\")");
}

TEST(LinuxSystemReaderTest, ReadsTheModelOfTheFirstProcessor) {
    const std::string cpuInfo = "processor\t: 0\nvendor_id\t: GenuineIntel\nmodel name\t: Intel(R) Core(TM) i7-8700 CPU @ 3.20GHz\n\nprocessor\t: 1\nmodel name\t: Another processor\n";
    EXPECT_EQ(LinuxSystemReader::readCpuName(cpuInfo), "Intel(R) Core(TM) i7-8700 CPU @ 3.20GHz");
    EXPECT_EQ(LinuxSystemReader::readCpuName("processor\t: 0\nBogoMIPS\t: 108.00\nCPU implementer\t: 0x41\n"), "");
}

TEST(LinuxSystemReaderTest, ReadsWholeTextsAndSingleValues) {
    test::TemporaryDirectory folder;
    folder.write("product_name", "  ThinkPad X1 Carbon Gen 11 \nsecond line\n");
    EXPECT_EQ(LinuxSystemReader::readValue(folder.getPath() / "product_name"), "ThinkPad X1 Carbon Gen 11");
    EXPECT_EQ(LinuxSystemReader::readText(folder.getPath() / "product_name"), "  ThinkPad X1 Carbon Gen 11 \nsecond line\n");
    EXPECT_EQ(LinuxSystemReader::readText(folder.getPath() / "missing"), "");
    EXPECT_EQ(LinuxSystemReader::readValue(folder.getPath() / "missing"), "");
}

} // namespace haylen::platform
