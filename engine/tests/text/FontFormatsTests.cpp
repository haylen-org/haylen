#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/test/FakeTextFontFace.hpp"
#include "haylen/test/FakeTextFontFormat.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFaceClient.hpp"
#include "haylen/text/FontFormat.hpp"
#include "haylen/text/FontFormatClient.hpp"
#include "haylen/text/FontFormats.hpp"
#include "haylen/text/FontFormatsClient.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"
#include "support/Owners.hpp"

namespace haylen::text {

// Reads fonts through formats that plugins add in C++ and through the contract, one whose files hold a face of their own and one that packs an OpenType font.
class FontFormatsTest : public ::testing::Test {
  protected:
    // A face in an em square of 100 units whose glyph 1, the letter A, is a square with an outline and whose glyph 2, a star, paints itself red.
    class BlockFace final : public FontFace {
      public:
        explicit BlockFace(int em = 100) noexcept : unitsPerEm(em) {}

        [[nodiscard]] Metrics getMetrics() const override {
            return {.unitsPerEm = unitsPerEm, .glyphCount = 3, .ascender = 80, .descender = -20, .lineGap = 0};
        }
        [[nodiscard]] std::uint32_t findGlyph(char32_t codePoint) const override {
            return codePoint == U'A' ? 1U : codePoint == U'\u2605' ? 2U : 0U;
        }
        [[nodiscard]] Glyph measure(std::uint32_t glyph) const override {
            return {.advance = 70, .left = 10, .bottom = 0, .right = 60, .top = 50, .colored = glyph == 2};
        }
        void drawOutline(std::uint32_t, Pen& pen) const override {
            pen.moveTo({10.0F, 0.0F});
            pen.lineTo({10.0F, 50.0F});
            pen.lineTo({60.0F, 50.0F});
            pen.lineTo({60.0F, 0.0F});
        }
        void paint(std::uint32_t, int width, int height, std::span<std::uint8_t> pixels) const override {
            for (std::size_t pixel = 0; pixel < static_cast<std::size_t>(width) * static_cast<std::size_t>(height); ++pixel) {
                pixels[pixel * 4] = 255;
                pixels[pixel * 4 + 3] = 255;
            }
        }

      private:
        int unitsPerEm;
    };

    // Reads the files that start with the bytes "BLOCK", each as the face of the test.
    class BlockFormat final : public FontFormat {
      public:
        explicit BlockFormat(int em = 100) noexcept : unitsPerEm(em) {}

        [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override {
            return kExtensions;
        }
        [[nodiscard]] bool recognizes(std::span<const std::uint8_t> file) const override {
            return std::ranges::equal(file.first(std::min(file.size(), kBlock.size())), kBlock, {}, {}, [](char letter) { return static_cast<std::uint8_t>(letter); });
        }
        [[nodiscard]] Decoded decode(std::vector<std::uint8_t> file, unsigned int) const override {
            return {.bytes = std::move(file), .face = std::make_shared<BlockFace>(unitsPerEm)};
        }

      private:
        static constexpr std::array<std::string_view, 1> kExtensions{".block"};
        int unitsPerEm;
    };

    [[nodiscard]] static std::vector<std::uint8_t> blockFile() {
        return {kBlock.begin(), kBlock.end()};
    }

    // The sentence of the failure of a call.
    [[nodiscard]] static std::string refusal(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }

    static constexpr std::string_view kBlock = "BLOCK";
    static constexpr std::string_view kPacked = "PACK";
};

TEST_F(FontFormatsTest, ReadsTheFilesOfAFormatOfAPluginWhileItsOwnerLives) {
    FontFormats formats;
    EXPECT_FALSE(formats.recognizes(blockFile()));
    EXPECT_EQ(formats.decode(test::FontCollection::read("noto-sans-hebrew-regular.ttf")).face, nullptr);

    core::LifetimeSource plugin;
    const core::Connection connection = formats.add(std::make_shared<BlockFormat>(), plugin.getLifetime());
    EXPECT_TRUE(formats.recognizes(blockFile()));
    EXPECT_NE(formats.decode(blockFile()).face, nullptr);
    EXPECT_EQ(formats.getExtensions(), (std::vector<std::string>{".ttf", ".otf", ".ttc", ".block"}));

    plugin.end();
    EXPECT_FALSE(connection.isConnected());
    EXPECT_EQ(refusal([&] { static_cast<void>(formats.decode(blockFile(), 0, "fonts/toy.block")); }), "The font \"fonts/toy.block\" is damaged, or it is not a file of a font format that the engine or a plugin reads, which are .ttf, .otf, .ttc.");
}

// The face of a format is checked before any font divides by its em square.
TEST_F(FontFormatsTest, RefusesAFormatWithoutExtensionsAndAFaceWithoutAnEmSquare) {
    FontFormats formats;
    EXPECT_THROW(static_cast<void>(formats.add(nullptr, {})), std::invalid_argument);
    static_cast<void>(formats.add(std::make_shared<BlockFormat>(0), {}));
    EXPECT_NE(refusal([&] { static_cast<void>(formats.decode(blockFile(), 0, "fonts/toy.block")); }).find("The font \"fonts/toy.block\" opened as a face with 3 glyphs, an em square of 0 units"), std::string::npos);
}

// The glyphs of a face take their widths, their distance fields and their own colors from it.
TEST_F(FontFormatsTest, DrawsTheOutlinesAndTheColorsOfAFaceOfItsOwn) {
    test::EngineFixture fixture;
    TrueTypeFont font(fixture.engine().getGraphics(), {.bytes = blockFile(), .face = std::make_shared<BlockFace>()});
    EXPECT_TRUE(font.hasGlyph(U'A'));
    EXPECT_FALSE(font.hasGlyph(U'B'));
    EXPECT_FALSE(font.hasColorGlyph(U'A'));
    EXPECT_TRUE(font.hasColorGlyph(U'\u2605'));
    EXPECT_FLOAT_EQ(font.getAscent(50.0F), 40.0F);
    EXPECT_FLOAT_EQ(font.getLineHeight(50.0F), 50.0F);

    const std::shared_ptr<const Layout> laid = font.layout("AA", {.size = 50.0F});
    ASSERT_EQ(laid->glyphs.size(), 2U);
    EXPECT_EQ(laid->glyphs[0].index, 1U);
    EXPECT_NEAR(laid->size.x, 70.0F, 0.01F);

    const Font::Glyph& letter = font.getGlyph(1);
    EXPECT_TRUE(letter.visible);
    EXPECT_FALSE(letter.image.isValid());
    EXPECT_NEAR(letter.ink.width, 24.0F, 0.01F);
    EXPECT_NEAR(letter.ink.height, 24.0F, 0.01F);
    EXPECT_GT(letter.source.width, letter.ink.width);

    const Font::Glyph& star = font.getGlyph(2);
    ASSERT_TRUE(star.image.isValid());
    const graphics::Image raster = star.image.rasterize(1.0F);
    EXPECT_EQ(raster.getWidth(), 24);
    EXPECT_EQ(raster.getPixel(12, 12), math::Color(1.0F, 0.0F, 0.0F, 1.0F));
}

TEST_F(FontFormatsTest, LoadsTheFilesOfFormatsOfAPluginOfAnyLanguage) {
    test::FakeTextFontFace face;
    test::FakeTextFontFormat format;
    const std::vector<std::uint8_t> hebrew = test::FontCollection::read("noto-sans-hebrew-regular.ttf");
    test::EngineFixture fixture({{"content/fonts/toy.block", std::string(kBlock)}, {"content/fonts/hebrew.pack", std::string(kPacked) + std::string(hebrew.begin(), hebrew.end())}});
    const FontFormatsClient client(fixture.engine().findObject(core::Names::intern(FontFormatsClient::kName)));
    const core::LifetimesClient lifetimes(fixture.engine().findObject(core::Names::intern(core::LifetimesClient::kName)));
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});

    // One format reads both files, the first as a face of its own and the second by unpacking the OpenType font after its first bytes.
    // clang-format off
    face.answers.getMetrics = [] { return FontFaceClient::Metrics{.unitsPerEm = 100, .glyphCount = 2, .ascender = 80, .descender = -20, .lineGap = 0, .next = nullptr}; };
    face.answers.findGlyph = [](char32_t codePoint) { return codePoint == U'A' ? 1U : 0U; };
    face.answers.measure = [](std::uint32_t) { return FontFaceClient::Glyph{.advance = 60, .left = 0, .bottom = 0, .right = 50, .top = 50, .colored = false, .next = nullptr}; };
    face.answers.drawOutline = [](std::uint32_t, HaylenSink segments) {
        const std::array<FontFaceClient::Segment, 3> contour{{
            {.curve = FontFaceClient::Curve::Move, .to = {0.0F, 0.0F}, .first = {}, .second = {}, .next = nullptr},
            {.curve = FontFaceClient::Curve::Line, .to = {0.0F, 50.0F}, .first = {}, .second = {}, .next = nullptr},
            {.curve = FontFaceClient::Curve::Quadratic, .to = {50.0F, 0.0F}, .first = {50.0F, 50.0F}, .second = {}, .next = nullptr},
        }};
        for (const FontFaceClient::Segment& segment : contour) {
            const HaylenTextFontFaceSegment item = FontFaceClient::Segment::toC(segment);
            segments.write(segments.user, &item);
        }
    };
    format.answers.listExtensions = [](HaylenSink extensions) {
        for (const std::string_view text : {".block", ".pack"}) {
            const HaylenTextFontFormatExtension extension = FontFormatClient::Extension::toC({.text = text, .next = nullptr});
            extensions.write(extensions.user, &extension);
        }
    };
    const auto startsWith = [](std::span<const std::byte> file, std::string_view start) { return file.size() >= start.size() && std::string_view(reinterpret_cast<const char*>(file.data()), start.size()) == start; };
    format.answers.recognizes = [startsWith](std::span<const std::byte> file) { return startsWith(file, kBlock) || startsWith(file, kPacked); };
    format.answers.getKind = [startsWith](std::span<const std::byte> file) { return startsWith(file, kBlock) ? FontFormatClient::Kind::Face : FontFormatClient::Kind::OpenType; };
    format.answers.open = [&face](std::span<const std::byte>, std::uint32_t) { return face.getClient(); };
    format.answers.unpack = [](std::span<const std::byte> file, HaylenSink chunks) {
        const std::span<const std::byte> packed = file.subspan(kPacked.size());
        for (const std::span<const std::byte> part : {packed.first(packed.size() / 2), packed.subspan(packed.size() / 2)}) {
            const HaylenTextFontFormatChunk chunk = FontFormatClient::Chunk::toC({.data = part, .next = nullptr});
            chunks.write(chunks.user, &chunk);
        }
    };
    // clang-format on
    client.add(format.getClient(), owner);
    assets::Manager& assets = fixture.engine().getAssets();
    core::LifetimeSource extensions;
    assets.addExtensions("font", {".block", ".pack"}, extensions.getLifetime());

    {
        const std::shared_ptr<Font> toy = assets.load<std::shared_ptr<Font>>("font", "fonts/toy.block");
        EXPECT_NEAR(toy->layout("AA", {.size = 50.0F})->size.x, 60.0F, 0.01F);
        EXPECT_TRUE(toy->getGlyph(1).visible);
        const std::shared_ptr<Font> unpacked = assets.load<std::shared_ptr<Font>>("font", "fonts/hebrew.pack");
        EXPECT_TRUE(unpacked->hasGlyph(U'\u05D0'));
        EXPECT_EQ(std::ranges::count(face.calls, "release"), 0);
        EXPECT_EQ(toy->getTypesetter(), fixture.engine().getService<FontLibrary>().getTypesetter());
    }

    lifetimes.end(owner);
    EXPECT_FALSE(fixture.engine().getService<FontLibrary>().getFormats().recognizes(blockFile()));
}

// A face of the contract is let go once, with the last font that reads it.
TEST_F(FontFormatsTest, LetsAFaceOfAPluginGoWithItsFont) {
    test::FakeTextFontFace face;
    test::FakeTextFontFormat format;
    test::EngineFixture fixture;
    const FontFormatsClient client(fixture.engine().findObject(core::Names::intern(FontFormatsClient::kName)));
    // clang-format off
    face.answers.getMetrics = [] { return FontFaceClient::Metrics{.unitsPerEm = 100, .glyphCount = 1, .ascender = 80, .descender = -20, .lineGap = 0, .next = nullptr}; };
    format.answers.listExtensions = [](HaylenSink extensions) {
        const HaylenTextFontFormatExtension extension = FontFormatClient::Extension::toC({.text = ".block", .next = nullptr});
        extensions.write(extensions.user, &extension);
    };
    format.answers.recognizes = [](std::span<const std::byte> file) { return file.size() == kBlock.size(); };
    format.answers.getKind = [](std::span<const std::byte>) { return FontFormatClient::Kind::Face; };
    format.answers.open = [&face](std::span<const std::byte>, std::uint32_t) { return face.getClient(); };
    // clang-format on
    const HaylenHandle handle = client.add(format.getClient(), test::Owners::make(fixture.engine()));

    FontFormats& formats = fixture.engine().getService<FontLibrary>().getFormats();
    auto font = std::make_unique<TrueTypeFont>(fixture.engine().getGraphics(), formats.decode(blockFile()));
    client.remove(handle);
    EXPECT_FALSE(formats.recognizes(blockFile()));
    EXPECT_EQ(std::ranges::count(face.calls, "release"), 0);
    font.reset();
    EXPECT_EQ(std::ranges::count(face.calls, "release"), 1);
}

} // namespace haylen::text
