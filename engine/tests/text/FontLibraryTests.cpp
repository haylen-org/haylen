#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamiliesClient.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"

namespace haylen::text {

class FontLibraryTest : public ::testing::Test {
  protected:
    [[nodiscard]] FontLibrary& library() {
        return fixture.engine().getService<FontLibrary>();
    }

    // A family whose regular face is a copy of the default font, so the face it draws with tells it apart.
    [[nodiscard]] std::shared_ptr<FontFamily> makeFamily() {
        const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
        return std::make_shared<FontFamily>(FontFamily::Faces{.regular = std::make_shared<TrueTypeFont>(fixture.engine().getGraphics(), std::vector<std::uint8_t>(data.begin(), data.end()))});
    }

    [[nodiscard]] static std::map<std::string, std::string> files() {
        const std::vector<std::uint8_t> font = test::FontCollection::read("lilita-one-regular.ttf");
        return {{"content/fonts/title.ttf", {font.begin(), font.end()}}, {"content/fonts/notes.txt", "Notes"}};
    }

    test::EngineFixture fixture{files()};
};

TEST_F(FontLibraryTest, StartsWithTheFontsThatTheEngineEmbeds) {
    const std::shared_ptr<FontFamily> defaultFamily = library().findFamily(FontLibrary::kDefaultName);
    const std::shared_ptr<FontFamily> monospaceFamily = library().findFamily(FontLibrary::kMonospaceName);

    ASSERT_NE(defaultFamily, nullptr);
    ASSERT_NE(monospaceFamily, nullptr);
    EXPECT_EQ(defaultFamily, library().getDefaultFamily());
    EXPECT_EQ(defaultFamily->getFaces().regular, library().getDefaultFont());
    EXPECT_EQ(defaultFamily->getFaces().mono, library().getMonospaceFont());
    EXPECT_EQ(monospaceFamily->getFaces().regular, library().getMonospaceFont());
    EXPECT_EQ(defaultFamily->getFaces().systemFonts, library().getSystemFonts());
    EXPECT_EQ(library().findFamily("title"), nullptr);
    EXPECT_EQ(library().getFamilyNames(), (std::vector<std::string>{"default", "monospace"}));
}

TEST_F(FontLibraryTest, AnswersANameWithTheFamilyAddedLastWhileItsOwnerLives) {
    const std::shared_ptr<FontFamily> first = makeFamily();
    const std::shared_ptr<FontFamily> second = makeFamily();
    core::LifetimeSource app;
    core::LifetimeSource plugin;
    const std::uint64_t start = library().getRevision();

    core::Connection title = library().addFamily("title", first, app.getLifetime());
    library().addFamily("title", second, plugin.getLifetime());
    library().addFamily("default", first, plugin.getLifetime());
    EXPECT_EQ(library().findFamily("title"), second);
    EXPECT_EQ(library().findFamily("default"), first);
    EXPECT_EQ(library().getFamilyNames(), (std::vector<std::string>{"default", "monospace", "title"}));
    const std::uint64_t added = library().getRevision();
    EXPECT_GT(added, start);

    plugin.end();
    EXPECT_EQ(library().findFamily("title"), first);
    EXPECT_EQ(library().findFamily("default"), library().getDefaultFamily());
    const std::uint64_t ended = library().getRevision();
    EXPECT_GT(ended, added);

    title.setBlocked(true);
    EXPECT_EQ(library().findFamily("title"), nullptr);
    EXPECT_GT(library().getRevision(), ended);
    title.setBlocked(false);
    title.disconnect();
    EXPECT_EQ(library().findFamily("title"), nullptr);
    EXPECT_EQ(library().getFamilyNames(), (std::vector<std::string>{"default", "monospace"}));

    EXPECT_THROW(static_cast<void>(library().addFamily("", first, {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(library().addFamily("empty", std::make_shared<FontFamily>(FontFamily::Faces{}), {})), std::invalid_argument);
}

// A family added under `default` or `monospace` takes the place of the one of the engine everywhere, the mono text of the default family included, while the families of the engine alone keep its fonts and their names.
TEST_F(FontLibraryTest, ReplacesTheDefaultFamiliesWhileTheirOwnerLives) {
    const std::shared_ptr<Font> regular = library().getDefaultFont();
    const std::shared_ptr<Font> monospace = library().getMonospaceFont();
    const std::shared_ptr<FontFamily> text = makeFamily();
    const std::shared_ptr<FontFamily> code = makeFamily();
    core::LifetimeSource plugin;

    library().addFamily("monospace", code, plugin.getLifetime());
    EXPECT_EQ(library().getMonospaceFont(), code->getFaces().regular);
    EXPECT_EQ(library().getDefaultFont(), regular);
    EXPECT_EQ(library().getDefaultFamily()->getFaces().mono, code->getFaces().regular);
    library().addFamily("default", text, plugin.getLifetime());
    EXPECT_EQ(library().getDefaultFamily(), text);
    EXPECT_EQ(library().getDefaultFont(), text->getFaces().regular);
    EXPECT_NE(library().getEngineFamily()->getFaces().regular, text->getFaces().regular);
    EXPECT_NE(library().findFamily("engineMonospace")->getFaces().regular, code->getFaces().regular);
    EXPECT_THROW(library().addFamily("engine", text, plugin.getLifetime()), std::invalid_argument);
    EXPECT_THROW(library().addFamily("engineMonospace", text, plugin.getLifetime()), std::invalid_argument);

    plugin.end();
    EXPECT_EQ(library().getDefaultFont(), regular);
    EXPECT_EQ(library().getMonospaceFont(), monospace);
    EXPECT_EQ(library().getDefaultFamily()->getFaces().mono, monospace);
}

TEST_F(FontLibraryTest, AddsAFamilyOfAPluginOfAnyLanguageWhileItsOwnerLasts) {
    const FontFamiliesClient client(fixture.engine().findObject(core::Names::intern(FontFamiliesClient::kName)));
    const core::LifetimesClient lifetimes(fixture.engine().findObject(core::Names::intern(core::LifetimesClient::kName)));
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const std::shared_ptr<Font> regular = library().getDefaultFont();

    FontFamiliesClient::Family family;
    family.regular = "fonts/title.ttf";
    client.add("default", family, owner);
    EXPECT_NE(library().getDefaultFont(), regular);
    EXPECT_EQ(library().getDefaultFamily()->getFaces().systemFonts, library().getSystemFonts());
    lifetimes.end(owner);
    EXPECT_EQ(library().getDefaultFont(), regular);

    family.regular = "fonts/notes.txt";
    EXPECT_THROW(client.add("title", family, lifetimes.create({})), core::ContractError);
    family.regular = {};
    EXPECT_THROW(client.add("title", family, lifetimes.create({})), core::ContractError);
}

// The `[font]` tags of drawn rich text name the families of the library, and a text lays out again once the family of its name changes.
TEST_F(FontLibraryTest, GivesTheFontTagsOfRichTextTheFamiliesOfTheLibrary) {
    text::TextPlugin& plugin = fixture.engine().getService<text::TextPlugin>();
    const RichTextOptions options{.family = library().getDefaultFamily()};
    const std::shared_ptr<FontFamily> first = makeFamily();
    const std::shared_ptr<FontFamily> second = makeFamily();
    core::LifetimeSource owner;

    library().addFamily("title", first, owner.getLifetime());
    const Layout& laid = plugin.getDrawnText("[font=title]A[/font][font=monospace]B[/font]", options, {}, 0.0).getLayout();
    ASSERT_EQ(laid.glyphs.size(), 2U);
    EXPECT_EQ(laid.looks[laid.glyphs[0].look].font, first->getFaces().regular.get());
    EXPECT_EQ(laid.looks[laid.glyphs[1].look].font, library().getMonospaceFont().get());

    library().addFamily("title", second, owner.getLifetime());
    const Layout& again = plugin.getDrawnText("[font=title]A[/font][font=monospace]B[/font]", options, {}, 0.0).getLayout();
    ASSERT_EQ(again.glyphs.size(), 2U);
    EXPECT_EQ(again.looks[again.glyphs[0].look].font, second->getFaces().regular.get());
}

// Rich text drawn twice in one frame with options that lay it out apart keeps a layout for each.
TEST_F(FontLibraryTest, KeepsADrawnLayoutForEachWayOfLayingItOut) {
    TextPlugin& plugin = fixture.engine().getService<TextPlugin>();
    const RichTextOptions prose{.family = library().getDefaultFamily(), .maxWidth = 200.0F};
    RichTextOptions balanced = prose;
    balanced.balance = Balance::AllLines;
    RichTextOptions joined = prose;
    joined.ligatures = false;
    RichTextOptions code = prose;
    code.code = true;

    const RichText* first = &plugin.getDrawnText("office of the ffi", prose, {}, 0.0);
    EXPECT_NE(&plugin.getDrawnText("office of the ffi", balanced, {}, 0.0), first);
    EXPECT_NE(&plugin.getDrawnText("office of the ffi", joined, {}, 0.0), first);
    EXPECT_NE(&plugin.getDrawnText("office of the ffi", code, {}, 0.0), first);
}

} // namespace haylen::text
