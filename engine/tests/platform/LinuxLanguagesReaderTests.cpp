#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "platform/linux/LinuxLanguagesReader.hpp"

namespace haylen::platform {

TEST(LinuxLanguagesReaderTest, TurnsLocalesIntoLanguageTags) {
    EXPECT_EQ(LinuxLanguagesReader::toLanguageTag("pt_BR.UTF-8"), "pt-BR");
    EXPECT_EQ(LinuxLanguagesReader::toLanguageTag("sr_RS@latin"), "sr-RS");
    EXPECT_EQ(LinuxLanguagesReader::toLanguageTag("de"), "de");
    EXPECT_EQ(LinuxLanguagesReader::toLanguageTag("C.UTF-8"), "");
    EXPECT_EQ(LinuxLanguagesReader::toLanguageTag("POSIX"), "");
    EXPECT_EQ(LinuxLanguagesReader::toLanguageTag(""), "");

    EXPECT_EQ(LinuxLanguagesReader::read("pt_BR:pt:en", "", "", "pt_BR.UTF-8"), (std::vector<std::string>{"pt-BR", "pt", "en"}));
    EXPECT_EQ(LinuxLanguagesReader::read("", "", "", "en_GB.UTF-8"), (std::vector<std::string>{"en-GB"}));
    EXPECT_EQ(LinuxLanguagesReader::read("fr::C", "", "", "de_DE.UTF-8"), (std::vector<std::string>{"fr", "de-DE"}));
    EXPECT_TRUE(LinuxLanguagesReader::read("", "", "", "").empty());
}

// The first of LC_ALL, LC_MESSAGES and LANG that is set is the locale of messages, and gettext reads no LANGUAGE while that locale is C.
TEST(LinuxLanguagesReaderTest, ReadsTheLanguagesInTheOrderOfGettext) {
    EXPECT_EQ(LinuxLanguagesReader::read("", "es_ES.UTF-8", "fr_FR.UTF-8", "de_DE.UTF-8"), (std::vector<std::string>{"es-ES"}));
    EXPECT_EQ(LinuxLanguagesReader::read("", "", "fr_FR.UTF-8", "de_DE.UTF-8"), (std::vector<std::string>{"fr-FR"}));
    EXPECT_EQ(LinuxLanguagesReader::read("pt_BR:en", "", "", "C.UTF-8"), std::vector<std::string>());
    EXPECT_EQ(LinuxLanguagesReader::read("pt_BR:en", "C", "", "pt_BR.UTF-8"), std::vector<std::string>());
}

} // namespace haylen::platform
