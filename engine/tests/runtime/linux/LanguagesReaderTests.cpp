#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "runtime/linux/LanguagesReader.hpp"

namespace haylen::platform::linux {

TEST(LinuxLanguagesReaderTest, TurnsLocalesIntoLanguageTags) {
    EXPECT_EQ(LanguagesReader::toLanguageTag("pt_BR.UTF-8"), "pt-BR");
    EXPECT_EQ(LanguagesReader::toLanguageTag("sr_RS@latin"), "sr-RS");
    EXPECT_EQ(LanguagesReader::toLanguageTag("de"), "de");
    EXPECT_EQ(LanguagesReader::toLanguageTag("C.UTF-8"), "");
    EXPECT_EQ(LanguagesReader::toLanguageTag("POSIX"), "");
    EXPECT_EQ(LanguagesReader::toLanguageTag(""), "");

    EXPECT_EQ(LanguagesReader::read("pt_BR:pt:en", "", "", "pt_BR.UTF-8"), (std::vector<std::string>{"pt-BR", "pt", "en"}));
    EXPECT_EQ(LanguagesReader::read("", "", "", "en_GB.UTF-8"), (std::vector<std::string>{"en-GB"}));
    EXPECT_EQ(LanguagesReader::read("fr::C", "", "", "de_DE.UTF-8"), (std::vector<std::string>{"fr", "de-DE"}));
    EXPECT_TRUE(LanguagesReader::read("", "", "", "").empty());
}

// The first of LC_ALL, LC_MESSAGES and LANG that is set is the locale of messages, and gettext reads no LANGUAGE while that locale is C.
TEST(LinuxLanguagesReaderTest, ReadsTheLanguagesInTheOrderOfGettext) {
    EXPECT_EQ(LanguagesReader::read("", "es_ES.UTF-8", "fr_FR.UTF-8", "de_DE.UTF-8"), (std::vector<std::string>{"es-ES"}));
    EXPECT_EQ(LanguagesReader::read("", "", "fr_FR.UTF-8", "de_DE.UTF-8"), (std::vector<std::string>{"fr-FR"}));
    EXPECT_EQ(LanguagesReader::read("pt_BR:en", "", "", "C.UTF-8"), std::vector<std::string>());
    EXPECT_EQ(LanguagesReader::read("pt_BR:en", "C", "", "pt_BR.UTF-8"), std::vector<std::string>());
}

} // namespace haylen::platform::linux
