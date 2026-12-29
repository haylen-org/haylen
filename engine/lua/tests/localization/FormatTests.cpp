#include <gtest/gtest.h>

#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/Application.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/localization/FormatterProvider.hpp"
#include "haylen/lua/Application.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::localization {

class LocalizationFormatTest : public ::testing::Test {
  protected:
    using Client = haylen::localization::FormatterClient;

    // A formatter of a plugin, which writes every text in its own words, so the test sees which formatter wrote it.
    class WordsFormatter final : public haylen::localization::FormatterProvider {
      public:
        [[nodiscard]] std::string_view formatNumber(std::string_view, double, const Client::NumberOptions&) override {
            return "a number";
        }
        [[nodiscard]] std::string_view formatDate(std::string_view, std::int64_t, const Client::DateOptions&) override {
            return "a moment";
        }
        [[nodiscard]] std::string_view formatList(std::string_view, std::span<const HaylenString>, Client::ListType) override {
            return "a list";
        }
        [[nodiscard]] Client::Calendar getCalendar(std::string_view) override {
            return {.firstDay = Client::Weekday::Wednesday, .hourCycle = Client::HourCycle::H23};
        }
        [[nodiscard]] std::string_view getMonthName(std::string_view language, std::int32_t, Client::Width) override {
            month = std::format("a month in {}", language);
            return month;
        }
        [[nodiscard]] std::string_view getDayName(std::string_view, Client::Weekday, Client::Width) override {
            return "a day";
        }
        [[nodiscard]] std::string_view getDayPeriodName(std::string_view, Client::DayPeriod) override {
            return "a period";
        }

      private:
        std::string month;
    };

    // The plugin that provides the formatter in its engine, which takes the place of the formatter of the platform.
    class WordsPlugin final : public haylen::core::Plugin {
      public:
        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("test.words-formatter");
            definition.setName("Words Formatter");
            definition.provide(Client::kName, formatter.getObject());
        }

      private:
        WordsFormatter formatter;
    };

    // Adds the plugin to the set of the engine of a Lua app.
    class WordsApplication final : public haylen::core::Application {
      public:
        void configurePlugins(haylen::core::PluginSet& set) override {
            application.configurePlugins(set);
            set.add(std::make_unique<WordsPlugin>());
        }
        void configure(haylen::core::AppConfig& config) override {
            application.configure(config);
        }
        void start(haylen::core::Engine& engine) override {
            application.start(engine);
        }
        void stop(haylen::core::Engine& engine) override {
            application.stop(engine);
        }

      private:
        lua::Application application;
    };
};

TEST_F(LocalizationFormatTest, FormatsAndPicksPluralFormsFromLua) {
    test::LuaFixture fixture({{"content/i18n/ru/voice/intro.ogg", "x"}, {"content/voice/intro.ogg", "x"}});
    // clang-format off
    fixture.runLua(R"(
        localization = require('haylen.localization')
        localization.addTexts('en', {place = {one = '{count}st', two = '{count}nd', few = '{count}rd', other = '{count}th'}})
        localization.addTexts('ru', {apples = {one = '{count} яблоко', few = '{count} яблока', many = '{count} яблок', other = '{count} яблока'}})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return localization.text('place', {count = 22, ordinal = true}) .. ' ' .. localization.text('place', {count = 13, ordinal = true})"), "22nd 13th");
    EXPECT_EQ(fixture.lua("localization.setLanguage('ru') return localization.text('apples', {count = 3}) .. ', ' .. localization.text('apples', {count = 5}) .. ', ' .. localization.text('apples', {count = 21})"), "3 яблока, 5 яблок, 21 яблоко");
    EXPECT_EQ(fixture.lua("return localization.pluralCategory(5) .. ' ' .. localization.pluralCategory(3, {ordinal = true, language = 'en'})"), "many few");
    EXPECT_EQ(fixture.lua("return localization.formatNumber(1234.5, {language = 'en'}) .. ' ' .. localization.formatNumber(0.25, {style = 'percent', language = 'en'}) .. ' ' .. localization.formatNumber(1500, {style = 'compact', language = 'en'})"), "1,234.5 25% 1.5K");
    EXPECT_EQ(fixture.lua("return localization.formatNumber(9.99, {style = 'currency', currency = 'EUR', language = 'de'})"), "9,99 €");
    EXPECT_EQ(fixture.lua("return localization.formatDate(1791900300, {date = 'long', time = true, timeZoneOffset = 0, language = 'en'})"), "October 13, 2026, 2:05\u202FPM");
    EXPECT_EQ(fixture.lua("return localization.formatDate(1791900300, {date = false, time = true, timeZoneOffset = 3600, language = 'de'})"), "15:05");
    EXPECT_EQ(fixture.lua("return localization.formatList({'a', 'b', 'c'}, {type = 'or', language = 'en'})"), "a, b, or c");
    EXPECT_EQ(fixture.lua("return localization.assetPath('voice/intro.ogg') .. ' ' .. localization.assetPath('voice/outro.ogg')"), "i18n/ru/voice/intro.ogg voice/outro.ogg");

    EXPECT_NE(fixture.lua("localization.formatNumber(1, {style = 'money'})").find("The style of a number must be \"decimal\", \"percent\", \"currency\" or \"compact\"."), std::string::npos);
    EXPECT_NE(fixture.lua("localization.formatNumber(1, {digits = 2})").find("Unknown option \"digits\"."), std::string::npos);
    EXPECT_NE(fixture.lua("localization.formatNumber(0 / 0)").find("A number to format must be finite."), std::string::npos);
    EXPECT_NE(fixture.lua("localization.formatDate(0, {date = 'tiny'})").find("The date of a date format must be \"short\", \"medium\", \"long\", \"full\", \"month\" or false."), std::string::npos);
    EXPECT_NE(fixture.lua("localization.formatDate(0, {date = false})").find("A date format writes the date, the time or both. Give \"date\" a style or set \"time\" to true."), std::string::npos);
    EXPECT_NE(fixture.lua("localization.formatNumber(1, {style = 'currency', currency = 'euro'})").find("A currency is its ISO 4217 code of three capital letters, such as \"EUR\"."), std::string::npos);
    EXPECT_NE(fixture.lua("localization.formatDate(0, {timeZoneOffset = 70000})").find("A time zone offset runs from -64800 to 64800 seconds."), std::string::npos);

    for (const char* moment : {"0/0", "math.huge", "-math.huge", "1e300"}) {
        EXPECT_NE(fixture.lua(std::string("localization.formatDate(") + moment + ")").find("A moment to format is a finite number of seconds within the range of 64-bit integers."), std::string::npos) << moment;
    }

    EXPECT_NE(fixture.lua("localization.formatDate(math.maxinteger - 1023, {timeZoneOffset = 3600})").find("The moment is too far from 1970 to shift by the time zone offset."), std::string::npos);
    EXPECT_NE(fixture.lua("localization.formatDate(9e18)").find("The system cannot express the moment 9000000000000000000 in the time zone of the device."), std::string::npos);
    EXPECT_NE(fixture.lua("localization.formatList({'a'}, {type = 'xor'})").find("The type of a list must be \"and\" or \"or\"."), std::string::npos);
}

TEST_F(LocalizationFormatTest, ReadsTheLanguageOptionInAnyFormOfItsTag) {
    test::LuaFixture fixture;
    fixture.runLua("localization = require('haylen.localization')");
    EXPECT_EQ(fixture.lua("return localization.pluralCategory(3, {language = 'RU'}) .. ' ' .. localization.formatNumber(1234.5, {language = 'PT_br'})"), "few 1.234,5");
    EXPECT_NE(fixture.lua("localization.formatList({'a'}, {language = 'not a tag'})").find("The language tag \"not a tag\" is not valid."), std::string::npos);
}

TEST_F(LocalizationFormatTest, PicksPluralFormsByTheRulesThatAScriptAdds) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        localization = require('haylen.localization')
        localization.addTexts('tlh', {stars = {one = '{count} star', few = '{count} stars of a cluster', other = '{count} stars'}})
        localization.setLanguage('tlh')
        rules = {
            select = function(self, count) return count % 3 == 0 and 'few' or 'other' end,
            selectOrdinal = function(self, count) return 'one' end,
        }
        connection = localization.addPluralRules('tlh', rules)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return localization.text('stars', {count = 6}) .. ', ' .. localization.pluralCategory(4, {ordinal = true})"), "6 stars of a cluster, one");
    EXPECT_EQ(fixture.lua("connection:disconnect() return localization.text('stars', {count = 6})"), "6 stars");
    EXPECT_NE(fixture.lua("localization.addPluralRules('tlh', {select = rules.select})").find("The plural rules need the method \"selectOrdinal\""), std::string::npos);
}

TEST_F(LocalizationFormatTest, ReadsTheCalendarOfEachLanguage) {
    test::LuaFixture fixture;
    fixture.runLua("localization = require('haylen.localization')");
    EXPECT_EQ(fixture.lua("return localization.firstDay({language = 'en'}) .. ' ' .. localization.firstDay({language = 'de'}) .. ' ' .. localization.firstDay({language = 'ar'})"), "sunday monday saturday");
    EXPECT_EQ(fixture.lua("local days = localization.dayNames({width = 'short', language = 'en'}) return #days .. ' ' .. days[1] .. ' ' .. days[2]"), "7 Sun Mon");
    EXPECT_EQ(fixture.lua("local months = localization.monthNames({language = 'pt'}) return #months .. ' ' .. months[3]"), "12 março");
    EXPECT_EQ(fixture.lua("return localization.hourCycle({language = 'en'}) .. ' ' .. localization.hourCycle({language = 'fr'})"), "h12 h23");
    EXPECT_NE(fixture.lua("localization.dayNames({width = 'tiny'})").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("localization.firstDay({width = 'short'})").find("Unknown option \"width\"."), std::string::npos);
}

// A plugin of the engine that provides the formatter replaces the formatter of the platform for every module of the engine, and takes English from an app without languages.
TEST_F(LocalizationFormatTest, FormatsThroughTheFormatterOfAPlugin) {
    test::LuaFixture fixture({}, std::make_unique<WordsApplication>());
    fixture.runLua("localization = require('haylen.localization')");
    EXPECT_EQ(fixture.lua("return localization.formatNumber(5) .. ', ' .. localization.formatDate(0) .. ', ' .. localization.formatList({'a', 'b'})"), "a number, a moment, a list");
    EXPECT_EQ(fixture.lua("return localization.firstDay() .. ' ' .. localization.hourCycle() .. ' ' .. localization.monthNames()[1]"), "wednesday h23 a month in en");
    EXPECT_EQ(fixture.lua("localization.addTexts('de', {}) return localization.monthNames()[1]"), "a month in de");
}

} // namespace haylen::lua::localization
