#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/text/Direction.hpp"

namespace haylen::localization {

class CatalogTest : public ::testing::Test {
  protected:
    [[nodiscard]] static haylen::core::Variant arguments(const haylen::core::Json& value) {
        return haylen::core::VariantJson::fromJson(value);
    }

    // Reads a table as the file of a language, which outlives the call that reads it when the table is a temporary of that call.
    [[nodiscard]] static haylen::core::JsonReader texts(const haylen::core::Json& table) {
        return {table, "locale/texts.json"};
    }

    // Returns the sentence that refuses the table, or an empty text when the catalog adds it.
    [[nodiscard]] static std::string refusal(Catalog& catalog, const haylen::core::Json& table) {
        try {
            catalog.addTexts("en", texts(table));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    static void addEnglish(Catalog& catalog) {
        // clang-format off
        catalog.addTexts("en", texts(haylen::core::Json::parse(R"({
            "menu": {"play": "Play", "quit": "Quit"},
            "greeting": "Hello, {name}!",
            "coins": {"zero": "No coins", "one": "{count} coin", "other": "{count} coins"},
            "trees": {"other": "{count} trees"}
        })")));
        // clang-format on
    }
};

TEST_F(CatalogTest, TranslatesFormatsAndPluralizes) {
    Catalog catalog;
    addEnglish(catalog);
    EXPECT_EQ(catalog.getLanguage(), "en");
    EXPECT_EQ(catalog.getFallback(), "en");
    EXPECT_EQ(catalog.getText("menu.play"), "Play");
    EXPECT_EQ(catalog.getText("greeting", arguments({{"name", "Ana"}})), "Hello, Ana!");
    EXPECT_EQ(catalog.getText("coins", arguments({{"count", 0}})), "No coins");
    EXPECT_EQ(catalog.getText("coins", arguments({{"count", 1}})), "1 coin");
    EXPECT_EQ(catalog.getText("coins", arguments({{"count", 5}})), "5 coins");
    EXPECT_EQ(catalog.getText("coins", arguments({{"count", 2.5}})), "2.5 coins");
    EXPECT_EQ(catalog.getText("coins", arguments({{"count", 3.0}})), "3 coins");
    EXPECT_EQ(catalog.getText("coins"), "{count} coins");
    EXPECT_EQ(catalog.getText("trees", arguments({{"count", 1}})), "1 trees");
    EXPECT_EQ(catalog.getText("trees", arguments({{"count", 0}})), "0 trees");
    EXPECT_EQ(catalog.getText("missing.key"), "missing.key");
    EXPECT_TRUE(catalog.has("menu.quit"));
    EXPECT_FALSE(catalog.has("menu"));
}

TEST_F(CatalogTest, TranslatesIntoAPseudoLanguageThatShowsOverflowAndGaps) {
    Catalog catalog;
    addEnglish(catalog);
    catalog.addTexts("en", texts(haylen::core::Json::parse(R"({"story": "[b]Once[/b] upon {{a}} time"})")));
    catalog.setPseudo(true);
    EXPECT_TRUE(catalog.isPseudo());
    EXPECT_EQ(catalog.getText("menu.play"), "« Pláý .. »");
    EXPECT_EQ(catalog.getText("greeting", arguments({{"name", "Ana"}})), "« Hélló, Ana! .. »");
    EXPECT_EQ(catalog.getText("coins", arguments({{"count", 5}})), "« 5 çóíñs .. »");
    EXPECT_EQ(catalog.getText("story"), "« [b]Óñçé[/b] úpóñ {a} tímé .... »");
    EXPECT_EQ(catalog.getText("missing.key"), "missing.key");
    catalog.setPseudo(false);
    EXPECT_EQ(catalog.getText("menu.play"), "Play");
}

TEST_F(CatalogTest, ShowsKeysUnchangedBeforeAnyLanguageIsAdded) {
    const Catalog catalog;
    EXPECT_TRUE(catalog.getLanguage().empty());
    EXPECT_FALSE(catalog.has("menu.play"));
    EXPECT_EQ(catalog.getText("menu.play", arguments({{"count", 2}})), "menu.play");
}

TEST_F(CatalogTest, FallsBackAndMergesLanguages) {
    Catalog catalog;
    addEnglish(catalog);
    catalog.addTexts("pt-BR", texts(haylen::core::Json::parse(R"({"menu": {"play": "Jogar"}})")));
    catalog.addTexts("en", texts(haylen::core::Json::parse(R"({"menu": {"settings": "Settings"}})")));
    EXPECT_EQ(catalog.getLanguages(), (std::vector<std::string>{"en", "pt-BR"}));
    EXPECT_EQ(catalog.getLanguage(), "en");

    catalog.setLanguage("pt-BR");
    EXPECT_EQ(catalog.getText("menu.play"), "Jogar");
    EXPECT_EQ(catalog.getText("menu.quit"), "Quit");
    EXPECT_EQ(catalog.getText("menu.settings"), "Settings");

    catalog.setFallback("pt_br");
    EXPECT_EQ(catalog.getFallback(), "pt-BR");
    EXPECT_EQ(catalog.getText("menu.quit"), "menu.quit");
    EXPECT_THROW(catalog.setFallback("fr"), std::invalid_argument);
}

// Added texts lie over the ones before them until their owner ends or their connection goes, in any order, and a language leaves with the last of its texts.
TEST_F(CatalogTest, ShowsTheTextsUnderTheOnesThatLeave) {
    Catalog catalog;
    addEnglish(catalog);
    haylen::core::LifetimeSource mod;
    haylen::core::Connection patch = catalog.addTexts("en", texts(haylen::core::Json::parse(R"({"@direction": "rightToLeft", "menu": {"play": "Start", "mods": "Mods"}})")), mod.getLifetime());
    haylen::core::Connection top = catalog.addTexts("en", texts(haylen::core::Json::parse(R"({"menu": {"play": "Go"}})")));
    EXPECT_EQ(catalog.getText("menu.play"), "Go");
    EXPECT_EQ(catalog.getDirection("en"), haylen::text::Direction::RightToLeft);

    top.setBlocked(true);
    EXPECT_EQ(catalog.getText("menu.play"), "Start");
    top.setBlocked(false);

    const std::uint64_t before = catalog.getRevision();
    mod.end();
    EXPECT_FALSE(patch.isConnected());
    EXPECT_GT(catalog.getRevision(), before);
    EXPECT_EQ(catalog.getText("menu.play"), "Go");
    EXPECT_FALSE(catalog.has("menu.mods"));
    EXPECT_EQ(catalog.getDirection("en"), haylen::text::Direction::LeftToRight);
    top.disconnect();
    EXPECT_EQ(catalog.getText("menu.play"), "Play");

    haylen::core::Connection only = catalog.addTexts("pt", texts(haylen::core::Json::parse(R"({"menu": {"play": "Jogar"}})")));
    catalog.setFallback("pt");
    catalog.setLanguage("pt");
    only.disconnect();
    EXPECT_EQ(catalog.getLanguages(), std::vector<std::string>{"en"});
    EXPECT_EQ(catalog.getLanguage(), "en");
    EXPECT_EQ(catalog.getFallback(), "en");
}

// A layer lies over the added texts key by key, a higher layer over a lower one, in the current and then the fallback language, and its texts of another language wait until that language shows.
TEST_F(CatalogTest, LaysLayersOverTheAddedTables) {
    Catalog catalog;
    addEnglish(catalog);
    catalog.addTexts("pt", texts(haylen::core::Json::parse(R"({"menu": {"play": "Jogar"}})")));
    catalog.setLayer(2, "en", texts(haylen::core::Json::parse(R"({"menu": {"play": "Start"}})")));
    catalog.setLayer(1, "en", texts(haylen::core::Json::parse(R"({"menu": {"play": "Go", "quit": "Leave"}})")));
    catalog.setLayer(1, "pt_br", texts(haylen::core::Json::parse(R"({"menu": {"quit": "Sair"}})")));

    EXPECT_EQ(catalog.getText("menu.play"), "Start");
    EXPECT_EQ(catalog.getText("menu.quit"), "Leave");
    EXPECT_EQ(catalog.getLanguages(), (std::vector<std::string>{"en", "pt"}));

    catalog.setLanguage("pt");
    EXPECT_EQ(catalog.getText("menu.play"), "Jogar");
    EXPECT_EQ(catalog.getText("menu.quit"), "Leave");

    catalog.setLayer(1, "pt", texts(haylen::core::Json::parse(R"({"menu": {"quit": "Sair"}})")));
    EXPECT_EQ(catalog.getText("menu.quit"), "Sair");

    catalog.removeLayer(1);
    EXPECT_EQ(catalog.getText("menu.quit"), "Quit");
    EXPECT_THROW(catalog.setLayer(3, "en", texts(haylen::core::Json::array())), std::invalid_argument);
}

TEST_F(CatalogTest, HandlesBracesAndGroupsThatLookLikePlurals) {
    Catalog catalog;
    catalog.addTexts("en", texts(haylen::core::Json::parse(R"({"note": "{{literal}} {missing} {flag} {n} {oops", "odd": {"several": "a", "other": "b"}})")));
    EXPECT_EQ(catalog.getText("note", arguments({{"flag", true}, {"n", 3}})), "{literal} {missing} true 3 {oops");
    EXPECT_EQ(catalog.getText("odd.several"), "a");
    EXPECT_EQ(catalog.getText("odd.other"), "b");
    EXPECT_FALSE(catalog.has("odd"));

    EXPECT_THROW(catalog.addTexts("", texts(haylen::core::Json::object())), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(catalog.getText("note", arguments(haylen::core::Json::array()))), std::invalid_argument);
}

// A wrong entry names the file of its language and the key of the entry.
TEST_F(CatalogTest, NamesTheFileAndTheKeyOfAWrongEntry) {
    Catalog catalog;
    addEnglish(catalog);
    EXPECT_EQ(refusal(catalog, haylen::core::Json::parse(R"({"menu": {"count": 3}})")), "The key \"menu.count\" of \"locale/texts.json\" needs a text, a plural form or a group of entries, not 3.");
    EXPECT_EQ(refusal(catalog, haylen::core::Json::parse(R"({"@direction": "up"})")), "The key \"@direction\" of \"locale/texts.json\" needs \"leftToRight\" or \"rightToLeft\", not \"up\".");
    EXPECT_EQ(refusal(catalog, haylen::core::Json::array()), "The file \"locale/texts.json\" needs an object, not [].");
}

TEST_F(CatalogTest, RefusesTablesThatNestWithoutEnd) {
    constexpr int kLevels = 200000;
    std::string text;
    for (int level = 0; level < kLevels; ++level) {
        text += R"({"a":)";
    }

    text += R"("deep")";
    text.append(kLevels, '}');

    Catalog catalog;
    addEnglish(catalog);
    try {
        catalog.addTexts("en", texts(haylen::core::Json::parse(text)));
        ADD_FAILURE() << "A table that nests without end must be refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_TRUE(std::string(error.what()).ends_with("\" nests deeper than 32 levels.")) << error.what();
    }

    EXPECT_EQ(catalog.getText("menu.play"), "Play");
}

TEST_F(CatalogTest, FormatsTextsOutsideTheCatalogLikeItsOwn) {
    EXPECT_EQ(Catalog::format("You carry {gold} coins, {{gold}} {missing}.", arguments({{"gold", 30}})), "You carry 30 coins, {gold} {missing}.");
    EXPECT_THROW(static_cast<void>(Catalog::format("{gold}", arguments(haylen::core::Json::array()))), std::invalid_argument);
}

TEST_F(CatalogTest, NormalizesLanguageTags) {
    EXPECT_EQ(Catalog::normalizeTag("en"), "en");
    EXPECT_EQ(Catalog::normalizeTag("EN_us"), "en-US");
    EXPECT_EQ(Catalog::normalizeTag("pt_br"), "pt-BR");
    EXPECT_EQ(Catalog::normalizeTag("zh_hans_cn"), "zh-Hans-CN");
    EXPECT_EQ(Catalog::normalizeTag("es-419"), "es-419");
    EXPECT_EQ(Catalog::normalizeTag("ca-es-VALENCIA"), "ca-ES-valencia");
    EXPECT_EQ(Catalog::normalizeTag("de-CH-1901"), "de-CH-1901");
    EXPECT_EQ(Catalog::normalizeTag("en-US-u-mu-celsius"), "en-US");
    EXPECT_EQ(Catalog::normalizeTag("fil-PH-x-private"), "fil-PH");

    for (const char* text : {"", "e", "english", "en-", "en--US", "en US", "pt-BR-", "123", "en-Latn-Latn", "en-US-BR", "x-private", "pt.BR"}) {
        EXPECT_THROW(static_cast<void>(Catalog::normalizeTag(text)), std::invalid_argument) << text;
    }
}

// The tag itself wins, then the tag with the script that its region implies and without its last subtags, then the first language added of the same language whose script agrees.
TEST_F(CatalogTest, MatchesLanguageTagsInOrder) {
    Catalog catalog;
    for (const char* language : {"en", "pt", "pt-PT", "es-MX", "es-AR", "zh-Hans", "zh-Hant-TW"}) {
        catalog.addTexts(language, texts(haylen::core::Json::object()));
    }

    EXPECT_EQ(catalog.findBestMatch("PT_pt"), "pt-PT");
    EXPECT_EQ(catalog.findBestMatch("pt-BR"), "pt");
    EXPECT_EQ(catalog.findBestMatch("en-Latn-US"), "en");
    EXPECT_EQ(catalog.findBestMatch("es"), "es-MX");
    EXPECT_EQ(catalog.findBestMatch("es-CL"), "es-MX");
    EXPECT_EQ(catalog.findBestMatch("zh-Hans-CN"), "zh-Hans");
    EXPECT_EQ(catalog.findBestMatch("zh-Hant-HK"), "zh-Hant-TW");
    EXPECT_EQ(catalog.findBestMatch("zh-TW"), "zh-Hant-TW");
    EXPECT_EQ(catalog.findBestMatch("zh-HK"), "zh-Hant-TW");
    EXPECT_EQ(catalog.findBestMatch("zh-MO"), "zh-Hant-TW");
    EXPECT_EQ(catalog.findBestMatch("zh-CN"), "zh-Hans");
    EXPECT_EQ(catalog.findBestMatch("zh"), "zh-Hans");
    EXPECT_EQ(catalog.findBestMatch("de-DE"), std::nullopt);
    EXPECT_THROW(static_cast<void>(catalog.findBestMatch("pt BR")), std::invalid_argument);
}

// A language that the app writes with a region alone has the script of its region too, so a device in traditional Chinese never gets the simplified one.
TEST_F(CatalogTest, MatchesTheScriptThatARegionImplies) {
    Catalog catalog;
    for (const char* language : {"zh-CN", "zh-TW"}) {
        catalog.addTexts(language, texts(haylen::core::Json::object()));
    }

    EXPECT_EQ(catalog.findBestMatch("zh-Hant-HK"), "zh-TW");
    EXPECT_EQ(catalog.findBestMatch("zh-HK"), "zh-TW");
    EXPECT_EQ(catalog.findBestMatch("zh-Hans-SG"), "zh-CN");
    EXPECT_EQ(catalog.findBestMatch("zh"), "zh-CN");
}

// Without a choice of the app, the first language of the system with a close language wins, then the fallback, which is the first language added until the app names another.
TEST_F(CatalogTest, FollowsTheLanguagesOfTheSystem) {
    Catalog catalog;
    catalog.addTexts("ja", texts(haylen::core::Json::object()));
    catalog.addTexts("en", texts(haylen::core::Json::object()));
    catalog.addTexts("pt_BR", texts(haylen::core::Json::object()));
    EXPECT_TRUE(catalog.isFollowingSystem());
    EXPECT_EQ(catalog.getLanguage(), "ja");
    EXPECT_EQ(catalog.getLanguages(), (std::vector<std::string>{"ja", "en", "pt-BR"}));

    catalog.setSystemLanguages(std::vector<std::string>{"fr-FR", "pt-PT", "en"});
    EXPECT_EQ(catalog.getLanguage(), "pt-BR");
    catalog.setSystemLanguages(std::vector<std::string>{"de"});
    EXPECT_EQ(catalog.getLanguage(), "ja");
    catalog.setFallback("en");
    EXPECT_EQ(catalog.getLanguage(), "en");

    // A language added later that is closer to the system takes over.
    catalog.addTexts("de-DE", texts(haylen::core::Json::object()));
    EXPECT_EQ(catalog.getLanguage(), "de-DE");
    EXPECT_THROW(catalog.setSystemLanguages(std::vector<std::string>{"not a tag"}), std::invalid_argument);
}

// The choice of the app outlives changes of the system and languages added later, and falls back like the system does.
TEST_F(CatalogTest, KeepsTheChoiceOfTheAppUntilItFollowsTheSystemAgain) {
    Catalog catalog;
    catalog.setLanguage("PT_br");
    EXPECT_FALSE(catalog.isFollowingSystem());
    EXPECT_EQ(catalog.getLanguage(), "");
    catalog.addTexts("en", texts(haylen::core::Json::object()));
    EXPECT_EQ(catalog.getLanguage(), "en");
    catalog.addTexts("pt-BR", texts(haylen::core::Json::object()));
    EXPECT_EQ(catalog.getLanguage(), "pt-BR");

    catalog.setSystemLanguages(std::vector<std::string>{"en-GB"});
    EXPECT_EQ(catalog.getLanguage(), "pt-BR");
    catalog.setLanguage("de");
    EXPECT_EQ(catalog.getLanguage(), "en");
    catalog.followSystem();
    EXPECT_TRUE(catalog.isFollowingSystem());
    EXPECT_EQ(catalog.getLanguage(), "en");
    EXPECT_THROW(catalog.setLanguage("pt-"), std::invalid_argument);
}

// A table declares the direction of its language, which is left to right until a table says otherwise.
TEST_F(CatalogTest, DeclaresTheDirectionOfALanguage) {
    Catalog catalog;
    addEnglish(catalog);
    catalog.addTexts("ar", texts(haylen::core::Json::parse(R"({"@direction": "rightToLeft", "menu": {"play": "العب"}})")));
    catalog.addTexts("ar", texts(haylen::core::Json::parse(R"({"menu": {"quit": "خروج"}})")));
    EXPECT_EQ(catalog.getDirection("en"), haylen::text::Direction::LeftToRight);
    EXPECT_EQ(catalog.getDirection("ar"), haylen::text::Direction::RightToLeft);
    catalog.setLanguage("ar");
    EXPECT_EQ(catalog.getText("menu.play"), "العب");
    EXPECT_FALSE(catalog.has("@direction"));
    EXPECT_THROW(static_cast<void>(catalog.getDirection("xx")), std::invalid_argument);
}

TEST_F(CatalogTest, PicksPluralFormsByTheRulesThatTheAppAddsUntilTheirOwnerEnds) {
    Catalog catalog;
    addEnglish(catalog);
    catalog.addTexts("pt-BR", texts(haylen::core::Json::parse(R"({"coins": {"one": "{count} moeda", "many": "{count} moedas", "other": "{count} moedonas"}})")));
    catalog.setLanguage("pt-BR");
    EXPECT_EQ(catalog.getText("coins", arguments({{"count", 7}})), "7 moedonas");

    haylen::core::LifetimeSource owner;
    const Catalog::PluralRule rule{.select = [](double count) { return count > 5 ? PluralRuleClient::Category::Many : PluralRuleClient::Category::One; }, .selectOrdinal = {}};
    const std::uint64_t before = catalog.getRevision();
    const haylen::core::Connection connection = catalog.addPluralRules("PT", rule, owner.getLifetime());
    EXPECT_GT(catalog.getRevision(), before);
    EXPECT_EQ(catalog.getText("coins", arguments({{"count", 7}})), "7 moedas");
    EXPECT_EQ(catalog.selectOrdinal("pt-BR", 3), PluralRuleClient::Category::Other);
    EXPECT_EQ(catalog.selectPlural("en", 7), PluralRuleClient::Category::Other);

    const std::uint64_t added = catalog.getRevision();
    owner.end();
    EXPECT_FALSE(connection.isConnected());
    EXPECT_GT(catalog.getRevision(), added);
    EXPECT_EQ(catalog.getText("coins", arguments({{"count", 7}})), "7 moedonas");
    EXPECT_THROW(static_cast<void>(catalog.addPluralRules("pt", {}, {})), std::invalid_argument);
}

// A rule counts while a text is written, so a text keeps the rule and the forms that it began with, whatever the rule does to the catalog.
TEST_F(CatalogTest, WritesATextWhoseRuleReplacesItselfAndAddsTexts) {
    Catalog catalog;
    addEnglish(catalog);
    catalog.addTexts("en", texts(haylen::core::Json::parse(R"({"pears": {"one": "one pear", "other": "many pears"}})")));
    haylen::core::Connection own;
    const Catalog::PluralRule later{.select = [](double) { return PluralRuleClient::Category::Other; }, .selectOrdinal = {}};
    // clang-format off
    const auto select = [&](double) {
        own.disconnect();
        own = catalog.addPluralRules("en", later, {});
        catalog.addTexts("en", texts(haylen::core::Json::parse(R"({"plums": "plums"})")));
        return PluralRuleClient::Category::One;
    };
    // clang-format on

    own = catalog.addPluralRules("en", {.select = select, .selectOrdinal = {}}, {});
    EXPECT_EQ(catalog.getText("pears", arguments({{"count", 1}})), "one pear");
    EXPECT_EQ(catalog.getText("pears", arguments({{"count", 1}})), "many pears");
    EXPECT_EQ(catalog.getText("plums"), "plums");
}

} // namespace haylen::localization
