#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/SystemFonts.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"
#include "text/FontFile.hpp"

namespace haylen::text {

// An engine on a host whose only font of the system draws Japanese from the test font.
class SystemFontTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.device().addSystemFont(U"日本語", (test::TestPaths::getData() / "fonts" / "mplus-1p-regular.ttf").string());
    }

    [[nodiscard]] SystemFonts& systemFonts() {
        return *fixture.engine().getService<FontLibrary>().getSystemFonts();
    }

    [[nodiscard]] std::shared_ptr<FontFamily> defaultFamily() {
        return fixture.engine().getService<FontLibrary>().getDefaultFamily();
    }

    // Runs frames until every lookup of the fonts of the system answered.
    void settle() {
        fixture.frames(1);
        ASSERT_TRUE(fixture.frameUntil([this] { return !systemFonts().isWaiting(); }));
    }

    test::EngineFixture fixture;
};

// The letters keep empty places while the font of the system loads off the frame thread, and the family lays the text out again with it once it arrives, having read its file once for the whole word.
TEST_F(SystemFontTest, DrawsWhatNoFontOfTheFamilyHoldsWithTheFontOfTheSystem) {
    const std::shared_ptr<FontFamily> family = defaultFamily();
    const Style style{.size = 32.0F};
    const std::shared_ptr<const Layout> waiting = family->layout("日本語", style);
    EXPECT_TRUE(waiting->waitingForFonts);
    EXPECT_TRUE(waiting->glyphs.empty());
    EXPECT_GT(waiting->size.x, 0.0F);

    settle();
    ASSERT_EQ(systemFonts().getFaces().size(), 1U);
    EXPECT_EQ(fixture.device().getSystemFontReads(), 1);
    EXPECT_EQ(fixture.device().getSystemFontLookups(), 3);

    const std::shared_ptr<const Layout> drawn = family->layout("日本語", style);
    EXPECT_FALSE(drawn->waitingForFonts);
    ASSERT_EQ(drawn->glyphs.size(), 3U);

    for (const Layout::Glyph& glyph : drawn->glyphs) {
        EXPECT_EQ(drawn->looks[glyph.look].font, systemFonts().getFaces()[0].font.get());
    }
}

// A character that no font of the system draws is looked up once, and its text draws the missing glyph of the face from then on without waiting again.
TEST_F(SystemFontTest, LooksEveryCharacterUpOnce) {
    const std::shared_ptr<FontFamily> family = defaultFamily();
    const Style style{.size = 32.0F};
    EXPECT_TRUE(family->layout("한", style)->waitingForFonts);
    settle();
    const std::shared_ptr<const Layout> missing = family->layout("한", style);
    EXPECT_FALSE(missing->waitingForFonts);
    EXPECT_EQ(missing->glyphs.size(), 1U);
    EXPECT_FALSE(family->layout("한한", style)->waitingForFonts);
    fixture.frames(3);
    EXPECT_EQ(fixture.device().getSystemFontLookups(), 1);
    EXPECT_TRUE(systemFonts().getFaces().empty());
}

// A family without the fonts of the system never asks for them, and rich text lays itself out again once the font arrives.
TEST_F(SystemFontTest, LaysRichTextOutAgainAndLeavesFamiliesWithoutSystemFonts) {
    FontFamily alone(FontFamily::Faces{.regular = fixture.engine().getService<FontLibrary>().getDefaultFont()});
    EXPECT_FALSE(alone.layout("日", {.size = 32.0F})->waitingForFonts);
    fixture.frames(3);
    EXPECT_EQ(fixture.device().getSystemFontLookups(), 0);

    RichText rich("[b]日本[/b]", {.family = defaultFamily(), .size = 32.0F}, fixture.engine().getService<TextPlugin>().getRegistry());
    EXPECT_TRUE(rich.getLayout().waitingForFonts);
    settle();
    rich.update(0.0F);
    const Layout& laid = rich.getLayout();
    EXPECT_FALSE(laid.waitingForFonts);
    EXPECT_EQ(laid.looks[laid.glyphs[0].look].font, systemFonts().getFaces()[0].font.get());
}

// The faces of the system often come in collections, so a font reads the face that its options name and refuses one the collection lacks.
TEST_F(SystemFontTest, ReadsTheFaceOfACollection) {
    const std::vector<std::vector<std::uint8_t>> faces{test::FontCollection::read("crimson-text-regular.ttf"), test::FontCollection::read("mplus-1p-regular.ttf")};
    const std::vector<std::uint8_t> collection = test::FontCollection::build(faces);
    graphics::Device& device = fixture.engine().getGraphics();
    EXPECT_FALSE(TrueTypeFont(device, collection).hasGlyph(U'日'));
    EXPECT_TRUE(TrueTypeFont(device, collection, {.face = 1}).hasGlyph(U'日'));
    EXPECT_THROW(TrueTypeFont(device, collection, {.face = 2}), std::runtime_error);
    EXPECT_THROW(TrueTypeFont(device, collection, {.face = -1}), std::invalid_argument);

    const std::vector<std::uint8_t> cut(collection.begin(), collection.begin() + 18);
    EXPECT_THROW(TrueTypeFont(device, cut, {.face = 1}), std::runtime_error);
}

// A face whose file the system does not hand over is tried again after a pause, and the whole word draws with it once it reads.
TEST_F(SystemFontTest, TriesAFaceAgainThatTheSystemDidNotHandOver) {
    const test::TemporaryDirectory directory;
    const std::filesystem::path file = directory.getPath() / "late.ttf";
    fixture.device().addSystemFont(U"กน", file);
    const std::shared_ptr<FontFamily> family = defaultFamily();
    EXPECT_TRUE(family->layout("กน", {.size = 32.0F})->waitingForFonts);
    settle();
    EXPECT_TRUE(systemFonts().getFaces().empty());

    // The text shows the missing glyph meanwhile, also one that first draws after the lookup failed.
    EXPECT_EQ(family->layout("กน", {.size = 32.0F})->glyphs.size(), 2U);
    EXPECT_EQ(family->layout("นก", {.size = 32.0F})->glyphs.size(), 2U);

    std::vector<std::uint8_t> thai = test::FontCollection::read("noto-sans-thai-regular.ttf");
    test::TestFiles::write(file, thai);
    ASSERT_TRUE(fixture.frameUntil([this] { return !systemFonts().getFaces().empty(); }));
    for (const std::string_view text : {"กน", "นก"}) {
        const std::shared_ptr<const Layout> drawn = family->layout(text, {.size = 32.0F});
        ASSERT_EQ(drawn->glyphs.size(), 2U);
        for (const Layout::Glyph& glyph : drawn->glyphs) {
            EXPECT_EQ(drawn->looks[glyph.look].font, systemFonts().getFaces()[0].font.get());
        }
    }
}

// The emoji that a person types draws with the pictures of the emoji face of the system.
TEST_F(SystemFontTest, DrawsThePicturesOfAnEmojiFace) {
    const test::TemporaryDirectory directory;
    const std::vector<std::uint8_t> letters = test::FontCollection::read("mplus-1p-regular.ttf");
    const std::optional<FontFile> file = FontFile::read(std::span<const std::uint8_t>(letters));
    ASSERT_TRUE(file);
    const std::vector<std::uint8_t> png = graphics::Image(16, 16, math::Color::white()).encodePng();
    const std::filesystem::path path = directory.getPath() / "pictures.ttf";
    test::TestFiles::write(path, test::FontCollection::addPicture(letters, file->findGlyph(U'世'), file->getGlyphCount(), png, 16));
    fixture.device().addSystemFont(U"世", path);

    const std::shared_ptr<FontFamily> family = defaultFamily();
    EXPECT_TRUE(family->layout("世", {.size = 32.0F})->glyphs.empty());
    settle();
    const std::shared_ptr<const Layout> drawn = family->layout("世", {.size = 32.0F});
    ASSERT_EQ(drawn->glyphs.size(), 1U);
    EXPECT_TRUE(drawn->glyphs[0].image.isValid());
}

// A face whose glyphs are bitmaps in no format that the engine reads, or that lacks the character the platform named it for, is refused and never read again.
TEST_F(SystemFontTest, RefusesFacesTheEngineCannotDrawAndReadsThemOnce) {
    const test::TemporaryDirectory directory;
    const std::filesystem::path& folder = directory.getPath();
    const std::vector<std::uint8_t> bitmaps = test::FontCollection::addTable(test::FontCollection::read("mplus-1p-regular.ttf"), 0x43424454U);
    test::TestFiles::write(folder / "bitmaps.ttf", bitmaps);
    fixture.device().addSystemFont(U"한글", folder / "bitmaps.ttf");
    fixture.device().addSystemFont(U"ก", (test::TestPaths::getData() / "fonts" / "crimson-text-regular.ttf").string());

    const std::shared_ptr<FontFamily> family = defaultFamily();
    EXPECT_TRUE(family->layout("한ก", {.size = 32.0F})->waitingForFonts);
    settle();
    EXPECT_TRUE(family->layout("글", {.size = 32.0F})->waitingForFonts);
    settle();
    EXPECT_TRUE(systemFonts().getFaces().empty());
    EXPECT_EQ(fixture.device().getSystemFontReads(), 2);
    EXPECT_EQ(fixture.device().getSystemFontLookups(), 3);
}

} // namespace haylen::text
