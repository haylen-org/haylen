#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/test/FakeTextShaper.hpp"
#include "haylen/text/BitmapFont.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/text/Shaper.hpp"
#include "haylen/text/ShaperClient.hpp"
#include "haylen/text/Shapers.hpp"
#include "haylen/text/ShapersClient.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "haylen/text/Typesetter.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"

namespace haylen::text {

// Shapes the text of the default font through shapers that plugins add in C++ and through the contract.
class ShapersTest : public ::testing::Test {
  protected:
    // Sets every letter of a run, or every few letters that it joins, as the same glyph, one em apart, and leaves a run in another script than the one it takes to the others.
    class MonotoneShaper final : public Shaper {
      public:
        explicit MonotoneShaper(std::uint32_t drawnGlyph, std::size_t clusterShift = 0, std::size_t lettersOfGlyph = 1) noexcept : glyph(drawnGlyph), shift(clusterShift), letters(lettersOfGlyph) {}

        [[nodiscard]] bool shape(const Source& font, const Font::Run& run, std::vector<Glyph>& glyphs) override {
            fonts.push_back(font.id);
            for (std::size_t index = run.begin; index < run.end; index += letters) {
                glyphs.push_back({.index = glyph, .cluster = index + shift, .advance = static_cast<float>(font.unitsPerEm)});
            }

            return run.script == kLatin;
        }
        void releaseFont(std::uint64_t font) noexcept override {
            released.push_back(font);
        }

        std::vector<std::uint64_t> fonts;
        std::vector<std::uint64_t> released;

      private:
        std::uint32_t glyph;
        std::size_t shift;
        std::size_t letters;
    };

    [[nodiscard]] FontLibrary& library() {
        return fixture.engine().getService<FontLibrary>();
    }
    [[nodiscard]] Shapers& shapers() {
        return library().getTypesetter()->getShapers();
    }

    // The width of a text of the default font at the size 10.
    [[nodiscard]] float widthOf(const std::string& text) {
        return library().getDefaultFont()->layout(text, {.size = 10.0F})->size.x;
    }

    static constexpr std::uint32_t kLatin = 0x4C61746EU;

    test::FakeTextShaper fake;
    test::EngineFixture fixture;
};

// Text laid out before a shaper came or left is laid out again, and a run that the shaper leaves goes on to the shaper of the engine without the glyphs it wrote.
TEST_F(ShapersTest, ShapesTheRunsThatAShaperOfAPluginTakesWhileItsOwnerLives) {
    const float before = widthOf("ab");
    const float greek = widthOf("αβ");
    core::LifetimeSource plugin;
    const auto shaper = std::make_shared<MonotoneShaper>(7);
    const core::Connection connection = shapers().add(shaper, plugin.getLifetime());

    const std::shared_ptr<const Layout> laid = library().getDefaultFont()->layout("ab", {.size = 10.0F});
    ASSERT_EQ(laid->glyphs.size(), 2U);
    EXPECT_EQ(laid->glyphs[0].index, 7U);
    EXPECT_NEAR(laid->size.x, 20.0F, 0.01F);
    EXPECT_FLOAT_EQ(widthOf("αβ"), greek);
    EXPECT_FALSE(shaper->fonts.empty());

    plugin.end();
    EXPECT_FALSE(connection.isConnected());
    EXPECT_FLOAT_EQ(widthOf("ab"), before);
}

// A shaper that comes or leaves joins the letters into another count of characters, so the reveal follows the characters of the layout that shows and a text that showed whole stays whole.
TEST_F(ShapersTest, KeepsTheRevealOfATextWhoseCharactersAShaperChanges) {
    core::LifetimeSource plugin;
    static_cast<void>(shapers().add(std::make_shared<MonotoneShaper>(7, 0, 4), plugin.getLifetime()));
    const std::shared_ptr<RichTextRegistry> registry = fixture.engine().getService<TextPlugin>().getRegistry();
    RichText whole("abcdefgh", {.family = library().getDefaultFamily()}, registry);
    RichText typed("abcdefgh", {.family = library().getDefaultFamily(), .revealSpeed = 10.0F}, registry);
    whole.setVisibleCharacters(whole.getCharacterCount());
    typed.setVisibleCharacters(1);
    const std::size_t joined = typed.getCharacterCount();

    plugin.end();
    ASSERT_GT(typed.getCharacterCount(), joined);
    EXPECT_FALSE(whole.isRevealing());
    EXPECT_EQ(whole.getVisibleCharacters(), whole.getCharacterCount());
    typed.setVisibleCharacters(typed.getCharacterCount() - 1);
    typed.update(0.05F);
    EXPECT_EQ(typed.getVisibleCharacters(), typed.getCharacterCount() - 1);
    typed.update(0.06F);
    EXPECT_FALSE(typed.isRevealing());
}

TEST_F(ShapersTest, AsksTheShaperAddedLastFirstAndRefusesAGlyphOutsideItsRun) {
    static_cast<void>(shapers().add(std::make_shared<MonotoneShaper>(7), {}));
    core::Connection last = shapers().add(std::make_shared<MonotoneShaper>(8), {});
    EXPECT_EQ(library().getDefaultFont()->layout("ab", {.size = 10.0F})->glyphs.front().index, 8U);
    last.disconnect();
    EXPECT_EQ(library().getDefaultFont()->layout("ab", {.size = 10.0F})->glyphs.front().index, 7U);

    static_cast<void>(shapers().add(std::make_shared<MonotoneShaper>(7, 5), {}));
    EXPECT_THROW(static_cast<void>(library().getDefaultFont()->layout("ab", {.size = 10.0F})), std::runtime_error);
    EXPECT_THROW(static_cast<void>(shapers().add(nullptr, {})), std::invalid_argument);
}

// A shaper hears once that a font read another file or ended, under the id that it shaped the runs of the font with.
TEST_F(ShapersTest, LetsGoOfAFontThatReadsAnotherFileOrEnds) {
    const auto shaper = std::make_shared<MonotoneShaper>(7);
    static_cast<void>(shapers().add(shaper, {}));
    auto font = std::make_unique<TrueTypeFont>(fixture.engine().getGraphics(), FontFormat::Decoded{.bytes = test::FontCollection::read("lilita-one-regular.ttf")}, TrueTypeFont::Options{}, library().getTypesetter());
    static_cast<void>(font->layout("ab", {.size = 10.0F}));
    ASSERT_FALSE(shaper->fonts.empty());
    const std::uint64_t first = shaper->fonts.back();

    font->replace({.bytes = test::FontCollection::read("fira-sans-regular.otf")});
    EXPECT_EQ(shaper->released, (std::vector<std::uint64_t>{first}));
    static_cast<void>(font->layout("ab", {.size = 10.0F}));
    const std::uint64_t second = shaper->fonts.back();
    EXPECT_NE(second, first);
    font.reset();
    EXPECT_EQ(shaper->released, (std::vector<std::uint64_t>{first, second}));
}

// A family whose regular face shares no typesetter with the font library, such as a bitmap font made in code, still shapes its fallbacks through the shapers of plugins.
TEST_F(ShapersTest, ShapesTheFallbacksOfAFamilyOfABitmapFont) {
    const graphics::Texture digits = fixture.engine().getGraphics().createTexture(graphics::Image(80, 8));
    const auto bitmap = std::make_shared<BitmapFont>(BitmapFont::describeGrid({.characters = "0123456789", .cellWidth = 8.0F, .cellHeight = 8.0F}, digits.getSize()), std::vector<graphics::Texture>{digits});
    FontFamily family({.regular = bitmap, .fallbacks = {library().getDefaultFont()}});
    static_cast<void>(shapers().add(std::make_shared<MonotoneShaper>(7), {}));
    const std::shared_ptr<const Layout> laid = family.layout("1a", {.size = 8.0F});
    ASSERT_EQ(laid->glyphs.size(), 2U);
    EXPECT_EQ(laid->looks[laid->glyphs[1].look].font, library().getDefaultFont().get());
    EXPECT_EQ(laid->glyphs[1].index, 7U);
}

// The fonts of the engine alone keep the shaper of the engine, so what must always show never depends on a plugin.
TEST_F(ShapersTest, KeepsTheTextOfTheEngineItsOwn) {
    const float width = widthOf("ab");
    static_cast<void>(shapers().add(std::make_shared<MonotoneShaper>(7, 5), {}));
    EXPECT_THROW(static_cast<void>(widthOf("ab")), std::runtime_error);
    EXPECT_FLOAT_EQ(library().getEngineFamily()->layout("ab", {.size = 10.0F})->size.x, width);
}

TEST_F(ShapersTest, ShapesThroughAShaperOfAPluginOfAnyLanguageWhileItsOwnerLasts) {
    const ShapersClient client(fixture.engine().findObject(core::Names::intern(ShapersClient::kName)));
    const core::LifetimesClient lifetimes(fixture.engine().findObject(core::Names::intern(core::LifetimesClient::kName)));
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const float before = widthOf("ab");
    // clang-format off
    fake.answers.shape = [](const ShaperClient::Font& font, const ShaperClient::Run& run, HaylenSink glyphs) {
        EXPECT_FALSE(font.file.empty());
        EXPECT_EQ(run.text.size(), 2U);
        for (std::uint32_t index = run.begin; index < run.end; ++index) {
            const HaylenTextShaperGlyph glyph = ShaperClient::Glyph::toC({.glyph = 9, .cluster = index, .advance = static_cast<float>(font.unitsPerEm) * 2.0F, .offset = {}, .next = nullptr});
            glyphs.write(glyphs.user, &glyph);
        }

        return true;
    };
    // clang-format on
    client.add(fake.getClient(), owner);

    const std::shared_ptr<const Layout> laid = library().getDefaultFont()->layout("ab", {.size = 10.0F});
    ASSERT_EQ(laid->glyphs.size(), 2U);
    EXPECT_EQ(laid->glyphs[1].index, 9U);
    EXPECT_NEAR(laid->size.x, 40.0F, 0.01F);

    lifetimes.end(owner);
    EXPECT_FLOAT_EQ(widthOf("ab"), before);
}

} // namespace haylen::text
