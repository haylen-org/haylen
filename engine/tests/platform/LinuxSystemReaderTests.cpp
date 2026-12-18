#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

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

TEST(LinuxSystemReaderTest, ReadsTheBatteryOfTheDisplayDeviceOfUPower) {
    EXPECT_EQ(LinuxSystemReader::readBattery({}), Battery{.state = Battery::State::None});
    EXPECT_EQ(LinuxSystemReader::readBattery({.present = false, .type = 2, .state = 2, .percentage = 76.0}), Battery{.state = Battery::State::None});

    // A display device that sums up a mouse or a power supply is no battery of the computer.
    EXPECT_EQ(LinuxSystemReader::readBattery({.present = true, .type = 1, .state = 0, .percentage = 0.0}), Battery{.state = Battery::State::None});

    const std::vector<std::pair<std::uint32_t, Battery>> states{
        {0, {.level = 0.76F, .state = Battery::State::Unknown}}, {1, {.level = 0.76F, .charging = true, .state = Battery::State::Charging}}, {2, {.level = 0.76F, .state = Battery::State::Discharging}}, {3, {.level = 0.76F, .state = Battery::State::Discharging}}, {4, {.level = 0.76F, .state = Battery::State::Full}}, {5, {.level = 0.76F, .state = Battery::State::Full}}, {6, {.level = 0.76F, .state = Battery::State::Discharging}},
    };

    for (const auto& [state, battery] : states) {
        EXPECT_EQ(LinuxSystemReader::readBattery({.present = true, .type = 2, .state = state, .percentage = 76.0}), battery) << state;
    }

    // A percentage outside the range leaves the level unknown.
    EXPECT_FALSE(LinuxSystemReader::readBattery({.present = true, .type = 2, .state = 2, .percentage = 140.0}).level);
    EXPECT_FALSE(LinuxSystemReader::readBattery({.present = true, .type = 2, .state = 2, .percentage = -1.0}).level);
}

TEST(LinuxSystemReaderTest, TurnsLocalesIntoLanguageTags) {
    EXPECT_EQ(LinuxSystemReader::toLanguageTag("pt_BR.UTF-8"), "pt-BR");
    EXPECT_EQ(LinuxSystemReader::toLanguageTag("sr_RS@latin"), "sr-RS");
    EXPECT_EQ(LinuxSystemReader::toLanguageTag("de"), "de");
    EXPECT_EQ(LinuxSystemReader::toLanguageTag("C.UTF-8"), "");
    EXPECT_EQ(LinuxSystemReader::toLanguageTag("POSIX"), "");
    EXPECT_EQ(LinuxSystemReader::toLanguageTag(""), "");

    EXPECT_EQ(LinuxSystemReader::readLanguages("pt_BR:pt:en", "", "", "pt_BR.UTF-8"), (std::vector<std::string>{"pt-BR", "pt", "en"}));
    EXPECT_EQ(LinuxSystemReader::readLanguages("", "", "", "en_GB.UTF-8"), (std::vector<std::string>{"en-GB"}));
    EXPECT_EQ(LinuxSystemReader::readLanguages("fr::C", "", "", "de_DE.UTF-8"), (std::vector<std::string>{"fr", "de-DE"}));
    EXPECT_TRUE(LinuxSystemReader::readLanguages("", "", "", "").empty());
}

// The first of LC_ALL, LC_MESSAGES and LANG that is set is the locale of messages, and gettext reads no LANGUAGE while that locale is C.
TEST(LinuxSystemReaderTest, ReadsTheLanguagesInTheOrderOfGettext) {
    EXPECT_EQ(LinuxSystemReader::readLanguages("", "es_ES.UTF-8", "fr_FR.UTF-8", "de_DE.UTF-8"), (std::vector<std::string>{"es-ES"}));
    EXPECT_EQ(LinuxSystemReader::readLanguages("", "", "fr_FR.UTF-8", "de_DE.UTF-8"), (std::vector<std::string>{"fr-FR"}));
    EXPECT_EQ(LinuxSystemReader::readLanguages("pt_BR:en", "", "", "C.UTF-8"), std::vector<std::string>());
    EXPECT_EQ(LinuxSystemReader::readLanguages("pt_BR:en", "C", "", "pt_BR.UTF-8"), std::vector<std::string>());
}

TEST(LinuxSystemReaderTest, NamesTheTimeZoneFromTzOrTheLocalTimeLink) {
    EXPECT_EQ(LinuxSystemReader::readTimeZone("", "/usr/share/zoneinfo/America/Sao_Paulo"), "America/Sao_Paulo");
    EXPECT_EQ(LinuxSystemReader::readTimeZone("", "../usr/share/zoneinfo/Etc/UTC"), "Etc/UTC");
    EXPECT_EQ(LinuxSystemReader::readTimeZone("", ""), "");
    EXPECT_EQ(LinuxSystemReader::readTimeZone("Europe/Berlin", "/usr/share/zoneinfo/Etc/UTC"), "Europe/Berlin");
    EXPECT_EQ(LinuxSystemReader::readTimeZone(":Asia/Tokyo", ""), "Asia/Tokyo");
    EXPECT_EQ(LinuxSystemReader::readTimeZone(":/usr/share/zoneinfo/Etc/GMT+3", ""), "Etc/GMT+3");
    EXPECT_EQ(LinuxSystemReader::readTimeZone("CET-1CEST,M3.5.0,M10.5.0/3", "/usr/share/zoneinfo/Etc/UTC"), "");
    EXPECT_EQ(LinuxSystemReader::readTimeZone("/etc/custom-zone", ""), "");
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
