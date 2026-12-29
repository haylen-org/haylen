#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/CatalogSourceProvider.hpp"
#include "haylen/localization/CatalogSourcesClient.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::localization {

// The catalog of an engine answers plugins through `haylen.localization.Catalogs`, and the sources of texts that plugins add through `haylen.localization.CatalogSources`, such as a service that updates the texts of the app from a server, lay their texts over the language files of the package while their owners last.
class CatalogSourcesTest : public ::testing::Test {
  protected:
    // A source that keeps the languages it was asked for and delivers what the test hands it.
    class Remote final : public CatalogSourceProvider {
      public:
        void load(std::string_view language) override {
            asked.emplace_back(language);
        }

        std::vector<std::string> asked;
    };

    CatalogSourcesTest() {
        fixture.frames(1);
        catalogs = find<CatalogsClient>();
        sources = find<CatalogSourcesClient>();
        lifetimes = find<core::LifetimesClient>();
    }

    template <typename Client> [[nodiscard]] Client find() {
        return Client(fixture.engine().findObject(core::Names::intern(Client::kName)));
    }

    [[nodiscard]] std::string getText(std::string_view key) const {
        return std::string(catalogs.getText(key, core::Variant()));
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    // Returns the sentence of the call, which must fail as invalid.
    [[nodiscard]] static std::string refusalOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
            return error.what();
        }

        ADD_FAILURE() << "The call passed.";
        return {};
    }

    // clang-format off
    test::EngineFixture fixture{{
        {"haylen.json", R"({"name": "Catalogs", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}, "localization": {"folder": "locale", "language": "en"}})"},
        {"content/locale/en.json", R"({"hello": "Hello", "bye": "Bye"})"},
        {"content/locale/pt.json", R"({"hello": "Olá", "bye": "Tchau"})"},
        {"content/voice/intro.ogg", "en"},
        {"content/i18n/pt/voice/intro.ogg", "pt"},
    }};
    // clang-format on
    CatalogsClient catalogs;
    CatalogSourcesClient sources;
    core::LifetimesClient lifetimes;
};

TEST_F(CatalogSourcesTest, LaysTheTextsOfARemoteSourceOverThePackageWhileItsOwnerLasts) {
    Remote remote;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenHandle source = sources.add("test.remote", remote.getClient(), owner);
    EXPECT_EQ(remote.asked, std::vector<std::string>{"en"});

    sources.deliver(source, "en", R"({"hello": "Hi"})");
    EXPECT_EQ(getText("hello"), "Hi");
    EXPECT_EQ(getText("bye"), "Bye");

    catalogs.setLanguage("pt");
    fixture.frames(1);
    EXPECT_EQ(remote.asked, (std::vector<std::string>{"en", "pt"}));
    EXPECT_EQ(getText("hello"), "Olá");

    sources.deliver(source, "pt", R"({"hello": "Oi"})");
    EXPECT_EQ(getText("hello"), "Oi");

    lifetimes.end(owner);
    EXPECT_EQ(getText("hello"), "Olá");
    EXPECT_EQ(resultOf([&] { sources.deliver(source, "pt", R"({"hello": "Oi"})"); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { sources.remove(source); }), HAYLEN_RESULT_STALE);
}

TEST_F(CatalogSourcesTest, LaysASourceAddedLaterOverOneAddedBeforeUntilItIsRemoved) {
    Remote first;
    Remote second;
    const HaylenHandle under = sources.add("test.first", first.getClient(), test::Owners::make(fixture.engine()));
    const HaylenHandle over = sources.add("test.second", second.getClient(), test::Owners::make(fixture.engine()));
    sources.deliver(over, "en", R"({"hello": "Hey"})");
    sources.deliver(under, "en", R"({"hello": "Hi", "bye": "See you"})");

    EXPECT_EQ(getText("hello"), "Hey");
    EXPECT_EQ(getText("bye"), "See you");

    sources.remove(over);
    EXPECT_EQ(getText("hello"), "Hi");
    sources.remove(under);
    EXPECT_EQ(getText("hello"), "Hello");
}

// An app that redraws on change draws the frame after a delivery that changes what shows, and the texts of a language that does not show wait for it without a frame.
TEST_F(CatalogSourcesTest, KeepsTheTextsOfALanguageThatDoesNotShowForLater) {
    Remote remote;
    const HaylenHandle source = sources.add("test.remote", remote.getClient(), test::Owners::make(fixture.engine()));
    core::Engine& engine = fixture.engine();
    fixture.frames(core::Engine::kSettleFrames + 2);
    ASSERT_FALSE(engine.isDrawing());

    sources.deliver(source, "pt", R"({"hello": "Oi"})");
    fixture.frames(1);
    EXPECT_FALSE(engine.isDrawing());
    EXPECT_EQ(getText("hello"), "Hello");

    sources.deliver(source, "en", R"({"hello": "Hi"})");
    fixture.frames(1);
    EXPECT_TRUE(engine.isDrawing());
    EXPECT_EQ(getText("hello"), "Hi");

    catalogs.setLanguage("pt");
    EXPECT_EQ(getText("hello"), "Oi");
}

// The texts of a source are read as a language file of the package is read, so a source cannot hand the catalog what a file could not hold.
TEST_F(CatalogSourcesTest, RefusesTextsThatALanguageFileCouldNotHold) {
    Remote remote;
    const HaylenHandle source = sources.add("test.remote", remote.getClient(), test::Owners::make(fixture.engine()));

    EXPECT_EQ(refusalOf([&] { sources.deliver(source, "en", R"({"hello": )"); }), R"(The localization table of "en" from the catalog source "test.remote" is not valid JSON, since it ends before its last value is complete.)");
    EXPECT_EQ(refusalOf([&] { sources.deliver(source, "en", R"({"hello": ])"); }), R"(The localization table of "en" from the catalog source "test.remote" is not valid JSON. Check line 1, column 11.)");

    EXPECT_EQ(refusalOf([&] { sources.deliver(source, "pt_br", "[]"); }), R"(The localization table of "pt-BR" from the catalog source "test.remote" needs an object, not [].)");
    EXPECT_EQ(refusalOf([&] { sources.deliver(source, "en", R"({"@direction": "sideways"})"); }), R"(The key "@direction" of the localization table of "en" from the catalog source "test.remote" needs "leftToRight" or "rightToLeft", not "sideways".)");
    EXPECT_FALSE(refusalOf([&] { sources.deliver(source, "not a tag!", "{}"); }).empty());
    EXPECT_EQ(refusalOf([&] { sources.add("remote", remote.getClient(), test::Owners::make(fixture.engine())); }), R"(The catalog source "remote" needs a name that starts with the id of its plugin and a dot, such as "remote-texts.Server".)");
    EXPECT_EQ(getText("hello"), "Hello");
}

// A plugin reaches every part of the catalog that the app reaches, so a plugin that provides the service in its place replaces all of it.
TEST_F(CatalogSourcesTest, AddsLanguagesAndChangesWhatTheTextsShow) {
    const std::uint64_t first = catalogs.getRevision();
    catalogs.addTexts("ar_eg", core::Variant::fromMap({{"@direction", core::Variant::fromString("rightToLeft")}, {"menu", core::Variant::fromMap({{"play", core::Variant::fromString("العب")}})}}), test::Owners::make(fixture.engine()));
    EXPECT_GT(catalogs.getRevision(), first);

    std::vector<std::string> languages;
    for (std::uint32_t index = 0; index < catalogs.getLanguageCount(); ++index) {
        languages.emplace_back(catalogs.getLanguageAt(index));
    }

    ASSERT_EQ(languages.size(), 3U);
    EXPECT_EQ(languages.back(), "ar-EG");
    EXPECT_EQ(refusalOf([&] { static_cast<void>(catalogs.getLanguageAt(3)); }), "The catalog has 3 languages, so it has no language at the place 3.");
    EXPECT_TRUE(catalogs.isRightToLeft("ar-EG"));
    EXPECT_FALSE(catalogs.isRightToLeft("en"));
    EXPECT_EQ(refusalOf([&] { static_cast<void>(catalogs.isRightToLeft("de")); }), R"(No localization table was added for "de".)");
    EXPECT_EQ(catalogs.findBestMatch("ar"), "ar-EG");
    EXPECT_EQ(catalogs.findBestMatch("de"), "");

    catalogs.setLanguage("ar");
    EXPECT_FALSE(catalogs.isFollowingSystem());
    EXPECT_EQ(getText("menu.play"), "العب");
    catalogs.setFallback("pt");
    EXPECT_EQ(getText("hello"), "Olá");
    EXPECT_EQ(refusalOf([&] { catalogs.setFallback("de"); }), R"(No localization table was added for "de".)");

    const std::uint64_t plain = catalogs.getRevision();
    catalogs.setPseudo(true);
    EXPECT_TRUE(catalogs.isPseudo());
    EXPECT_GT(catalogs.getRevision(), plain);
    EXPECT_EQ(getText("hello"), "« Ólá . »");
    catalogs.setPseudo(false);
    catalogs.followSystem();
    EXPECT_TRUE(catalogs.isFollowingSystem());
    EXPECT_EQ(refusalOf([&] { catalogs.addTexts("de", core::Variant::fromList({}), test::Owners::make(fixture.engine())); }), "The table of \"localization.addTexts\" needs an object, not [].");
}

// A picture or a voiced line has a file of its own in the languages that need one, and the common file serves the others.
TEST_F(CatalogSourcesTest, FindsTheFileOfAnAssetInTheCurrentLanguage) {
    EXPECT_EQ(catalogs.getAssetPath("voice/intro.ogg"), "voice/intro.ogg");
    catalogs.setLanguage("pt-BR");
    EXPECT_EQ(catalogs.getAssetPath("voice/intro.ogg"), "i18n/pt/voice/intro.ogg");
    EXPECT_EQ(catalogs.getAssetPath("voice/outro.ogg"), "voice/outro.ogg");
}

TEST_F(CatalogSourcesTest, FillsTheTextsOfPluginsAndTellsThemOfEveryNewLanguage) {
    const core::Variant arguments = core::Variant::fromMap({{"name", core::Variant::fromString("Ana")}, {"count", core::Variant::fromInteger(2)}});
    Remote remote;
    const HaylenHandle source = sources.add("test.remote", remote.getClient(), test::Owners::make(fixture.engine()));
    sources.deliver(source, "en", R"({"greeting": "Hello, {name}!", "apples": {"one": "{count} apple", "other": "{count} apples"}})");

    EXPECT_EQ(catalogs.getText("greeting", arguments), "Hello, Ana!");
    EXPECT_EQ(catalogs.getText("apples", arguments), "2 apples");
    EXPECT_TRUE(catalogs.has("greeting"));
    EXPECT_FALSE(catalogs.has("missing"));
    EXPECT_EQ(catalogs.getText("missing", core::Variant()), "missing");
    EXPECT_EQ(catalogs.getText("greeting", core::Variant::fromMap({{"name", core::Variant::fromList({core::Variant::fromInteger(1)})}})), "Hello, [1]!");
    EXPECT_EQ(refusalOf([&] { static_cast<void>(catalogs.getText("greeting", core::Variant::fromList({}))); }), "The arguments of a text are a map of their names, or nothing.");

    std::vector<std::string> heard;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const std::uint32_t type = find<core::TypesClient>().find(CatalogsClient::LanguageChanged::kName);
    // clang-format off
    find<core::EventsClient>().listen(type, core::ContractCallback::make<core::EventsClient::Delivery>([&heard](const core::EventsClient::Delivery& delivery) {
        const CatalogsClient::LanguageChanged changed = CatalogsClient::LanguageChanged::fromC(*static_cast<const HaylenLocalizationCatalogsLanguageChanged*>(delivery.event.pointer));
        heard.push_back(std::string(changed.previous) + ">" + std::string(changed.language));
    }), {.owner = owner, .priority = 0, .channel = "", .next = nullptr});
    // clang-format on

    catalogs.setLanguage("pt");
    EXPECT_EQ(catalogs.getLanguage(), "pt");
    EXPECT_EQ(catalogs.getFallback(), "en");
    fixture.frames(1);
    catalogs.followSystem();
    fixture.frames(1);
    lifetimes.end(owner);

    EXPECT_EQ(heard, (std::vector<std::string>{"en>pt", "pt>en"}));
    EXPECT_FALSE(refusalOf([&] { catalogs.setLanguage("not a tag!"); }).empty());
}

} // namespace haylen::localization
