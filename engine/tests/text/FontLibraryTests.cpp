#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "support/EngineFixture.hpp"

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

    test::EngineFixture fixture;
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

} // namespace haylen::text
