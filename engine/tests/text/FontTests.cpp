#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include <hb-raster.h>
#include <hb.h>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFace.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontFormat.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "math/HalfFloat.hpp"
#include "support/DamagedFonts.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"
#include "support/TestFiles.hpp"
#include "text/CoverageField.hpp"
#include "text/DistanceField.hpp"
#include "text/FontFile.hpp"

namespace haylen::text {

// Reads the test fonts next to the built-in font, and opens them with HarfBuzz to compare against.
class FontFileTest : public ::testing::Test {
  protected:
    // The pixels that the rasterizer of HarfBuzz covers for a glyph, in rows from the top, with the place of its top left corner from the pen on the baseline.
    struct Coverage {
        std::vector<std::uint8_t> pixels{};
        int width = 0;
        int height = 0;
        int x = 0;
        int y = 0;
    };

    [[nodiscard]] static std::vector<std::uint8_t> read(std::string_view name) {
        if (name == "default") {
            const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
            return {data.begin(), data.end()};
        }

        return test::FontCollection::read(name);
    }

    [[nodiscard]] static FontFile open(const std::vector<std::uint8_t>& data) {
        std::optional<FontFile> file = FontFile::read(data);
        if (!file) {
            throw std::runtime_error("The test font does not open.");
        }

        return std::move(*file);
    }

    [[nodiscard]] static float scaleFor(const FontFile& file, float size) {
        return size / static_cast<float>(file.getUnitsPerEm());
    }

    [[nodiscard]] static Coverage cover(const FontFile& file, std::uint32_t glyph, float scale) {
        const std::unique_ptr<hb_raster_draw_t, decltype(&hb_raster_draw_destroy)> raster(hb_raster_draw_create_or_fail(), &hb_raster_draw_destroy);
        hb_raster_draw_set_transform(raster.get(), scale, 0.0F, 0.0F, scale, 0.0F, 0.0F);
        hb_raster_draw_glyph(raster.get(), &file.getFont(), glyph);
        const std::unique_ptr<hb_raster_image_t, decltype(&hb_raster_image_destroy)> image(hb_raster_draw_render(raster.get()), &hb_raster_image_destroy);
        hb_raster_extents_t extents{};
        hb_raster_image_get_extents(image.get(), &extents);
        Coverage coverage{.width = static_cast<int>(extents.width), .height = static_cast<int>(extents.height), .x = extents.x_origin, .y = -(extents.y_origin + static_cast<int>(extents.height))};
        const std::span<const std::uint8_t> rows(hb_raster_image_get_buffer(image.get()), static_cast<std::size_t>(extents.stride) * extents.height);
        for (int row = coverage.height - 1; row >= 0; --row) {
            const std::span<const std::uint8_t> from = rows.subspan(static_cast<std::size_t>(row) * extents.stride, static_cast<std::size_t>(coverage.width));
            coverage.pixels.insert(coverage.pixels.end(), from.begin(), from.end());
        }

        return coverage;
    }

    // Reads a distance of a field, a half float from 0 to 1.
    [[nodiscard]] static float toFloat(std::uint16_t bits) {
        const auto exponent = static_cast<int>(bits >> 10U);
        const auto mantissa = static_cast<float>(bits & 0x3FFU);
        return exponent == 0 ? std::ldexp(mantissa, -24) : std::ldexp(1.0F + mantissa / 1024.0F, exponent - 15);
    }

    // A face in an em square of 100 units whose glyph 1 is a hill over a flat base, a cubic curve whose two control points are one point.
    class HillFace final : public FontFace {
      public:
        [[nodiscard]] Metrics getMetrics() const override {
            return {.unitsPerEm = 100, .glyphCount = 2, .ascender = 80, .descender = -20, .lineGap = 0};
        }
        [[nodiscard]] std::uint32_t findGlyph(char32_t codePoint) const override {
            return codePoint == U'A' ? 1U : 0U;
        }
        [[nodiscard]] Glyph measure(std::uint32_t) const override {
            return {.advance = 100, .left = 0, .bottom = 0, .right = 100, .top = 45, .colored = false};
        }
        void drawOutline(std::uint32_t, Pen& pen) const override {
            pen.moveTo({0.0F, 0.0F});
            pen.cubicTo({50.0F, 60.0F}, {50.0F, 60.0F}, {100.0F, 0.0F});
        }
        void paint(std::uint32_t, int, int, std::span<std::uint8_t>) const override {}
    };

    // How far the distances of a field stray at most from the distance to the nearest of the lines, in pixels, and the least distance of a pixel that lies two pixels or more inside them.
    struct Error {
        float largest = 0.0F;
        float leastInside = 0.0F;
    };

    [[nodiscard]] static Error compare(const DistanceField& field, const std::vector<std::vector<math::Vec2>>& lines, float reach) {
        Error error{.leastInside = reach};
        const auto width = static_cast<std::size_t>(field.width);
        for (std::size_t index = 0; index < field.distances.size(); ++index) {
            const math::Vec2 point{static_cast<float>(index % width) + static_cast<float>(field.offsetX) + 0.5F, static_cast<float>(index / width) + static_cast<float>(field.offsetY) + 0.5F};
            float nearest = reach;
            for (const std::vector<math::Vec2>& line : lines) {
                for (std::size_t corner = 0; corner < line.size(); ++corner) {
                    nearest = std::min(nearest, math::Geometry2D::distanceToSegment({line[corner], line[(corner + 1) % line.size()]}, point));
                }
            }

            const float distance = (toFloat(field.distances[index]) - 0.5F) * reach * 2.0F;
            error.largest = std::max(error.largest, std::abs(std::abs(distance) - nearest));
            if (distance > 0.0F && nearest >= 2.0F) {
                error.leastInside = std::min(error.leastInside, distance);
            }
        }

        return error;
    }

    // Fills the pixels of a field that the glyph covers once a synthetic bold moves it left and right by the weight, reading the field between its pixels along each row.
    [[nodiscard]] static std::vector<bool> spread(const DistanceField& field, float weight) {
        // clang-format off
        const auto read = [&field](int row, float x) {
            const float clamped = std::clamp(x, 0.0F, static_cast<float>(field.width - 1));
            const int left = static_cast<int>(clamped);
            const int right = std::min(left + 1, field.width - 1);
            const float share = clamped - static_cast<float>(left);
            const std::size_t start = static_cast<std::size_t>(row) * static_cast<std::size_t>(field.width);
            return toFloat(field.distances[start + static_cast<std::size_t>(left)]) * (1.0F - share) + toFloat(field.distances[start + static_cast<std::size_t>(right)]) * share;
        };
        // clang-format on
        std::vector<bool> filled(field.distances.size());
        for (int row = 0; row < field.height; ++row) {
            for (int column = 0; column < field.width; ++column) {
                const float x = static_cast<float>(column);
                filled[static_cast<std::size_t>(row * field.width + column)] = std::max(read(row, x - weight), read(row, x + weight)) > 0.5F;
            }
        }

        return filled;
    }

    // Counts the regions of pixels that share a value, joined through their sides, and leaves out the regions that touch the border when `inner` is set, which counts the holes of a shape.
    [[nodiscard]] static int countRegions(const std::vector<bool>& mask, int width, int height, bool value, bool inner) {
        std::vector<bool> seen(mask.size(), false);
        std::vector<int> pending;
        int regions = 0;
        for (int first = 0; first < width * height; ++first) {
            if (seen[static_cast<std::size_t>(first)] || mask[static_cast<std::size_t>(first)] != value) {
                continue;
            }

            bool touches = false;
            pending.assign(1, first);
            seen[static_cast<std::size_t>(first)] = true;

            while (!pending.empty()) {
                const int at = pending.back();
                pending.pop_back();
                const int x = at % width;
                const int y = at / width;
                touches = touches || x == 0 || y == 0 || x == width - 1 || y == height - 1;

                for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                    const int nx = x + dx;
                    const int ny = y + dy;
                    const std::size_t next = static_cast<std::size_t>(ny * width + nx);
                    if (nx >= 0 && ny >= 0 && nx < width && ny < height && !seen[next] && mask[next] == value) {
                        seen[next] = true;
                        pending.push_back(ny * width + nx);
                    }
                }
            }

            regions += inner && touches ? 0 : 1;
        }

        return regions;
    }
};

// A minimum scale lays text out at the largest size that fits its box, keeps text that fits at its size, and takes the smallest size for text that never fits.
TEST(FontTest, FitsTextInItsBox) {
    test::EngineFixture fixture;
    text::Font& font = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    const std::string_view title = "Treasure of the deep";
    const float natural = font.layout(title, {.size = 40.0F})->size.x;

    const std::shared_ptr<const text::Layout> line = font.layout(title, {.size = 40.0F, .maxWidth = natural * 0.6F, .minScale = 0.25F, .wrap = false});
    EXPECT_EQ(line->lineCount, 1U);
    EXPECT_LE(line->size.x, natural * 0.6F);
    EXPECT_GE(line->size.x, natural * 0.58F);

    const std::string_view story = "The tide rose over the reef while the crew counted the coins of the old wreck.";
    const std::shared_ptr<const text::Layout> paragraph = font.layout(story, {.size = 40.0F, .maxWidth = 300.0F, .maxHeight = 120.0F, .minScale = 0.25F});
    EXPECT_GT(paragraph->lineCount, 1U);
    EXPECT_LE(paragraph->size.y, 120.0F);
    EXPECT_GT(font.layout(story, {.size = 40.0F, .maxWidth = 300.0F})->size.y, 120.0F);

    EXPECT_EQ(font.layout(title, {.size = 40.0F, .maxWidth = natural + 10.0F, .minScale = 0.5F, .wrap = false})->size, font.layout(title, {.size = 40.0F})->size);
    EXPECT_EQ(font.layout(title, {.size = 40.0F, .maxWidth = 10.0F, .minScale = 0.5F, .wrap = false})->size, font.layout(title, {.size = 20.0F})->size);
}

TEST(FontTest, LaysOutWrapsAndAlignsText) {
    test::EngineFixture fixture;
    text::Font& font = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();

    const std::shared_ptr<const text::Layout> single = font.layout("Hello", {.size = 32.0F});
    EXPECT_EQ(single->lineCount, 1U);
    EXPECT_EQ(single->glyphs.size(), 5U);
    EXPECT_EQ(single->characters.size(), 5U);
    EXPECT_GT(single->size.x, 40.0F);
    EXPECT_NEAR(single->size.y, font.getLineHeight(32.0F), 0.01F);

    const std::shared_ptr<const text::Layout> wrapped = font.layout("one two three four five", {.size = 32.0F, .maxWidth = 120.0F});
    EXPECT_GT(wrapped->lineCount, 2U);
    EXPECT_FLOAT_EQ(wrapped->size.x, 120.0F);

    const std::shared_ptr<const text::Layout> lines = font.layout("a\n\nb", {.size = 20.0F});
    EXPECT_EQ(lines->lineCount, 3U);
    EXPECT_EQ(lines->characters[1].begin, 3U);

    const std::shared_ptr<const text::Layout> centered = font.layout("i\nwide text", {.size = 20.0F, .align = text::Alignment::Center});
    const std::shared_ptr<const text::Layout> right = font.layout("i\nwide text", {.size = 20.0F, .align = text::Alignment::Right});
    EXPECT_GT(centered->glyphs.front().position.x, 0.0F);
    EXPECT_GT(right->glyphs.front().position.x, centered->glyphs.front().position.x);
    EXPECT_EQ(font.measure("Hello", {.size = 32.0F}), single->size);
    EXPECT_GT(font.getAscent(32.0F), 0.0F);
    EXPECT_GT(font.toDistance(2.0F, 32.0F), 0.0F);
    EXPECT_FLOAT_EQ(font.toDistance(4.0F, 32.0F), font.toDistance(2.0F, 16.0F));

    const std::shared_ptr<const text::Layout> unicode = font.layout("Olá 世界", {.size = 24.0F});
    EXPECT_GE(unicode->glyphs.size(), 3U);
    font.sync();
    EXPECT_TRUE(font.getPage(0).isValid());
}

// Plain text draws a line under itself or through itself across every line it wraps into, and a layout without the lines stays apart in the cache.
TEST(FontTest, UnderlinesAndStrikesPlainText) {
    test::EngineFixture fixture;
    text::Font& font = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    const auto count = [](const text::Layout& layout, text::Layout::Box::Kind kind) { return std::ranges::count(layout.boxes, kind, &text::Layout::Box::kind); };
    const std::shared_ptr<const text::Layout> plain = font.layout("Read me twice", {.size = 32.0F, .maxWidth = 140.0F});
    const std::shared_ptr<const text::Layout> underlined = font.layout("Read me twice", {.size = 32.0F, .maxWidth = 140.0F, .underline = true});
    const std::shared_ptr<const text::Layout> struck = font.layout("Read me twice", {.size = 32.0F, .strike = true});
    EXPECT_EQ(count(*plain, text::Layout::Box::Kind::Underline), 0);
    EXPECT_EQ(count(*underlined, text::Layout::Box::Kind::Underline), static_cast<std::ptrdiff_t>(underlined->lineCount));
    EXPECT_GT(underlined->lineCount, 1U);
    EXPECT_EQ(count(*struck, text::Layout::Box::Kind::Strike), 1);
    EXPECT_EQ(underlined->size, plain->size);
}

TEST(FontTest, GrowsTheAtlasWhenGlyphsDoNotFit) {
    test::EngineFixture fixture;
    const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
    text::TrueTypeFont font(fixture.engine().getGraphics(), std::vector<std::uint8_t>(data.begin(), data.end()), {.bakeSize = 48.0F, .spread = 6, .atlasSize = 64});

    // Glyphs that fit replace the pixels of the page in place, and a grown atlas becomes a new page, so text queued before keeps the image its coordinates were measured on.
    static_cast<void>(font.layout(".", {.size = 48.0F}));
    font.sync();
    const graphics::Texture first = font.getPage(0);
    static_cast<void>(font.layout(",", {.size = 48.0F}));
    font.sync();
    EXPECT_EQ(font.getPage(0), first);

    const std::shared_ptr<const text::Layout> layout = font.layout("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789", {.size = 48.0F});
    font.sync();
    EXPECT_EQ(layout->glyphs.size(), 62U);
    EXPECT_NE(font.getPage(0), first);
    EXPECT_EQ(first.getWidth(), 64);
    EXPECT_GT(font.getPage(0).getWidth(), 64);
    EXPECT_GT(font.getPage(0).getHeight(), 64);

    for (const text::Layout::Glyph& glyph : layout->glyphs) {
        EXPECT_LE(glyph.source.x + glyph.source.width, static_cast<float>(font.getPage(0).getWidth()));
        EXPECT_LE(glyph.source.y + glyph.source.height, static_cast<float>(font.getPage(0).getHeight()));
    }
}

// Every draw that adds glyphs hands the atlas to the device, and the frame sends to the GPU once, in place, regions of neighbors that together take no more than the smallest one that holds the glyphs of every draw.
TEST(FontTest, UploadsOnlyTheRegionOfTheGlyphsThatTheDrawsOfAFrameAdded) {
    test::EngineFixture fixture;
    fixture.frames(1);
    const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
    text::TrueTypeFont font(fixture.engine().getGraphics(), std::vector<std::uint8_t>(data.begin(), data.end()));
    fixture.frames(1);
    const graphics::Texture page = font.getPage(0);
    const std::uint64_t image = page.getResource()->getImage().id;

    std::optional<math::Rect2D> added;
    int drawn = 0;
    for (const char* line : {"Harbor", "Lighthouse", "Quay 42", "Market", "Pier & dock", "Zephyr"}) {
        const std::shared_ptr<const text::Layout> layout = font.layout(line, {.size = 24.0F});
        ASSERT_NE(layout, nullptr);
        for (const text::Layout::Glyph& glyph : layout->glyphs) {
            if (glyph.source.isEmpty()) {
                continue;
            }

            added = added ? added->merged(glyph.source) : glyph.source;
            ++drawn;
        }

        font.sync();
    }

    fixture.frames(1);
    ASSERT_TRUE(added.has_value());
    const auto regionBytes = static_cast<std::size_t>(added->width * added->height) * sizeof(std::uint16_t);
    const std::size_t pageBytes = static_cast<std::size_t>(page.getWidth() * page.getHeight()) * sizeof(std::uint16_t);
    EXPECT_GT(fixture.device().getGpu().getLastFrame().imageWrites, 0);
    EXPECT_LT(fixture.device().getGpu().getLastFrame().imageWrites, drawn / 2);
    EXPECT_GT(fixture.device().getGpu().getLastFrame().imageWriteBytes, 0U);
    EXPECT_LE(fixture.device().getGpu().getLastFrame().imageWriteBytes, regionBytes);
    EXPECT_LT(regionBytes, pageBytes);
    EXPECT_EQ(font.getPage(0).getResource()->getImage().id, image);

    // A frame that draws glyphs the atlas already holds sends nothing.
    static_cast<void>(font.layout("Harbor", {.size = 24.0F}));
    font.sync();
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 0);
}

// A glyph wider than any texture of the device fails every time it is drawn, rather than drawing nothing after the first failure, and it fails before its distance field is computed.
TEST(FontTest, FailsAgainForAGlyphNoAtlasHolds) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const int limit = device.getMaxTextureSize();
    const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
    text::TrueTypeFont font(device, std::vector<std::uint8_t>(data.begin(), data.end()), {.bakeSize = static_cast<float>(limit), .spread = limit / 8});
    EXPECT_THROW(static_cast<void>(font.layout("W", {.size = 32.0F})), std::runtime_error);
    EXPECT_THROW(static_cast<void>(font.layout("W", {.size = 32.0F})), std::runtime_error);
    EXPECT_THROW(static_cast<void>(font.getGlyph(100000)), std::out_of_range);

    const std::vector<std::uint8_t> bytes(data.begin(), data.end());
    EXPECT_THROW(text::TrueTypeFont(device, bytes, {.bakeSize = static_cast<float>(limit) * 2.0F}), std::invalid_argument);
    EXPECT_THROW(text::TrueTypeFont(device, bytes, {.spread = -1}), std::invalid_argument);
    EXPECT_THROW(text::TrueTypeFont(device, bytes, {.atlasSize = 0}), std::invalid_argument);
}

// A synthetic bold spreads strokes along the baseline by at most a quarter of the counter of the letter o, so a heavy face keeps the dot of its i apart from the stem and the counter of its o open, while a face with wide counters takes the whole weight.
TEST_F(FontFileTest, KeepsTheHolesOfLettersInSyntheticBold) {
    test::EngineFixture fixture;
    const std::vector<std::uint8_t> data = read("lilita-one-regular.ttf");
    const auto heavy = std::make_shared<FontFamily>(FontFamily::Faces{.regular = std::make_shared<TrueTypeFont>(fixture.engine().getGraphics(), data)});
    const float weight = heavy->layout("o", {.size = 48.0F, .bold = true})->looks[0].weight;
    EXPECT_GT(weight, 0.0F);
    EXPECT_LT(weight, 48.0F * 0.03F);
    const auto light = std::make_shared<FontFamily>(FontFamily::Faces{.regular = fixture.engine().getService<text::FontLibrary>().getDefaultFont()});
    EXPECT_FLOAT_EQ(light->layout("o", {.size = 48.0F, .bold = true})->looks[0].weight, 48.0F * 0.03F);

    // The fonts bake at 48 pixels, so a pixel of the field is a pixel of the text at that size.
    const FontFile file = open(data);
    const float scale = scaleFor(file, 48.0F);
    const std::optional<DistanceField> dotted = DistanceField::build(file, file.findGlyph('i'), scale, 8);
    const std::optional<DistanceField> round = DistanceField::build(file, file.findGlyph('o'), scale, 8);
    ASSERT_TRUE(dotted && round);
    EXPECT_EQ(countRegions(spread(*dotted, weight), dotted->width, dotted->height, true, false), 2);
    EXPECT_EQ(countRegions(spread(*round, weight), round->width, round->height, false, true), 1);
}

// A file that holds no font, or whose character map lies outside the file, is not a font.
TEST_F(FontFileTest, RejectsFilesWithoutAFont) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    EXPECT_THROW(TrueTypeFont(device, std::vector<std::uint8_t>()), std::runtime_error);
    EXPECT_THROW(TrueTypeFont(device, test::TestFiles::bytes("not a font")), std::runtime_error);
    EXPECT_THROW(TrueTypeFont(device, std::vector<std::uint8_t>{0, 1, 0}), std::runtime_error);
    EXPECT_THROW(TrueTypeFont(device, std::vector<std::uint8_t>{0, 1, 0, 0, 0, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}), std::runtime_error);

    std::vector<std::uint8_t> data = read("default");
    test::DamagedFonts::moveTablePastTheEnd(data, "cmap");
    EXPECT_THROW(TrueTypeFont(device, data), std::runtime_error);
}

// A composite glyph made of itself would draw forever, so it draws nothing while the glyph keeps its advance.
TEST_F(FontFileTest, DrawsNothingForAGlyphMadeOfItself) {
    test::EngineFixture fixture;
    std::vector<std::uint8_t> data = read("crimson-text-regular.ttf");
    const std::uint32_t glyph = open(data).findGlyph('A');
    test::DamagedFonts::makeGlyphOfItself(data, glyph);
    TrueTypeFont font(fixture.engine().getGraphics(), data);

    // The box of the glyph stays in the file, so its place in the atlas exists, and both the first picture and the exact field leave it empty.
    const FontFile file = open(data);
    const float scale = scaleFor(file, 48.0F);
    const std::optional<DistanceField> box = DistanceField::measure(file, glyph, scale, 8);
    ASSERT_TRUE(box.has_value());
    std::vector<std::uint16_t> image(static_cast<std::size_t>(box->width) * static_cast<std::size_t>(box->height), 0xFFFF);
    CoverageField().write(file, glyph, scale, 8, *box, image, box->width);
    EXPECT_EQ(std::ranges::count(image, 0), std::ssize(image));
    std::ranges::fill(image, 0xFFFF);
    DistanceField::write(file, glyph, scale, 8, *box, image, box->width);
    EXPECT_EQ(std::ranges::count(image, 0), std::ssize(image));
    EXPECT_GT(font.measure("A", {.size = 20.0F}).x, 0.0F);
}

// The location of an outline past the end of the table of outlines reads as a glyph without an outline, and a character map that counts more segments than it holds reads as a font without characters.
TEST_F(FontFileTest, ReadsOffsetsAndCountsPastTheirTablesAsMissing) {
    test::EngineFixture fixture;
    std::vector<std::uint8_t> data = read("crimson-text-regular.ttf");
    const std::uint32_t glyph = open(data).findGlyph('A');
    test::DamagedFonts::moveOutlinePastTheEnd(data, glyph);
    TrueTypeFont font(fixture.engine().getGraphics(), data);
    EXPECT_FALSE(font.getGlyph(glyph).visible);

    std::vector<std::uint8_t> counted = read("crimson-text-regular.ttf");
    test::DamagedFonts::overcountSegments(counted);
    TrueTypeFont unmapped(fixture.engine().getGraphics(), counted);
    EXPECT_FALSE(unmapped.hasGlyph(U'A'));
}

// A character map that names glyphs past the count of glyphs of the file maps no character, and text that the shaper turns into such glyphs lays out with the glyph of missing characters.
TEST_F(FontFileTest, LaysOutGlyphsPastTheCountOfTheFileAsMissing) {
    test::EngineFixture fixture;
    std::vector<std::uint8_t> data = read("crimson-text-regular.ttf");
    test::DamagedFonts::shrinkGlyphCount(data, 1);
    TrueTypeFont font(fixture.engine().getGraphics(), data);
    EXPECT_FALSE(font.hasGlyph(U'A'));
    const float width = font.measure("Zebra", {.size = 20.0F}).x;
    EXPECT_TRUE(std::isfinite(width));
    EXPECT_GE(width, 0.0F);
}

// A table of advances shorter than the count of advances it claims, and an em square of no units, still measure finite text.
TEST_F(FontFileTest, MeasuresFontsWithTruncatedAdvancesAndNoEmSquare) {
    test::EngineFixture fixture;
    std::vector<std::uint8_t> data = read("crimson-text-regular.ttf");
    test::DamagedFonts::overcountAdvances(data);
    test::DamagedFonts::removeEmSquare(data);
    TrueTypeFont font(fixture.engine().getGraphics(), data);
    EXPECT_TRUE(std::isfinite(font.getAscent(20.0F)));
    EXPECT_TRUE(std::isfinite(font.getLineHeight(20.0F)));
    const float width = font.measure("Zebra", {.size = 20.0F}).x;
    EXPECT_TRUE(std::isfinite(width));
    EXPECT_GT(width, 0.0F);
}

// The inside of a distance field covers the pixels the glyph covers, and every pixel holds its distance to the outline, for the quadratic curves of TrueType outlines and the cubic curves of CFF outlines alike, and for kana whose edge nearest to the corner of their box ends in a corner.
TEST_F(FontFileTest, BuildsDistanceFieldsFromWholeOutlines) {
    const std::array<std::pair<std::string_view, std::u32string_view>, 4> fonts{{
        {"default", U"Sphinx&@8Og"},
        {"fira-sans-regular.otf", U"Sphinx&@8Og"},
        {"crimson-text-regular.ttf", U"Sphinx&@8Og"},
        {"noto-sans-cjk-regular.otf", U"\u3072\u306A\u3089"},
    }};

    for (const auto& [name, characters] : fonts) {
        const FontFile file = open(read(name));
        const float scale = scaleFor(file, 64.0F);
        for (const char32_t character : characters) {
            const std::uint32_t glyph = file.findGlyph(character);
            const std::optional<DistanceField> field = DistanceField::build(file, glyph, scale, 8);
            ASSERT_TRUE(field.has_value()) << name;

            // Pixels the edge crosses may go either way, so only clearly covered and clearly empty pixels count.
            const Coverage coverage = cover(file, glyph, scale);
            int agreeing = 0;
            int counted = 0;
            for (int row = 0; row < coverage.height; ++row) {
                for (int column = 0; column < coverage.width; ++column) {
                    const int covered = coverage.pixels[static_cast<std::size_t>(row * coverage.width + column)];
                    if (covered > 64 && covered < 192) {
                        continue;
                    }

                    const std::uint16_t distance = field->distances[static_cast<std::size_t>((row + coverage.y - field->offsetY) * field->width + column + coverage.x - field->offsetX)];
                    agreeing += (distance >= math::HalfFloat::fromFloat(0.5F)) == (covered >= 192) ? 1 : 0;
                    ++counted;
                }
            }

            EXPECT_GE(agreeing, counted * 995 / 1000) << name << " " << static_cast<int>(character);
        }

        EXPECT_FALSE(DistanceField::build(file, file.findGlyph(' '), scale, 8).has_value());
        EXPECT_TRUE(DistanceField::readOutlines(file, file.findGlyph(' '), scale, 0.05F).empty());

        // The outlines fill the area that the rasterizer covers, with a positive area around them whichever way the font winds.
        for (const char32_t character : characters) {
            const std::uint32_t glyph = file.findGlyph(character);
            const std::vector<std::vector<math::Vec2>> outlines = DistanceField::readOutlines(file, glyph, scale, 0.05F);
            const Coverage coverage = cover(file, glyph, scale);
            const float covered = static_cast<float>(std::accumulate(coverage.pixels.begin(), coverage.pixels.end(), 0)) / 255.0F;
            float area = 0.0F;
            for (const std::vector<math::Vec2>& outline : math::Polygon2D::unite(outlines)) {
                area += math::Geometry2D::signedArea(outline);
            }

            EXPECT_NEAR(area, covered, covered * 0.02F) << name << " " << static_cast<int>(character);
        }

        // The other two kana cross themselves, so no single line of theirs is the edge of the glyph there.
        for (const char32_t character : name == "noto-sans-cjk-regular.otf" ? std::u32string_view(U"\u3089") : characters) {
            const std::uint32_t glyph = file.findGlyph(character);
            const std::optional<DistanceField> field = DistanceField::build(file, glyph, scale, 8);
            ASSERT_TRUE(field.has_value()) << name;
            EXPECT_LT(compare(*field, DistanceField::readOutlines(file, glyph, scale, 0.05F), 8.0F).largest, 0.1F) << name << " " << static_cast<int>(character);
        }
    }
}

// Many glyphs of the Chinese and Japanese fonts of the systems have curves whose two control points are one point, which stay curves.
TEST_F(FontFileTest, KeepsTheCurvesWhoseControlPointsMeet) {
    const std::optional<FontFile> file = FontFile::read(FontFormat::Decoded{.face = std::make_shared<HillFace>()});
    ASSERT_TRUE(file.has_value());
    const std::optional<DistanceField> field = DistanceField::build(*file, 1, 1.0F, 8);
    ASSERT_TRUE(field.has_value());

    // The hill rises to 45 units over its middle.
    const auto filled = [&field](int up) { return toFloat(field->distances[static_cast<std::size_t>((-up - field->offsetY) * field->width + 50 - field->offsetX)]) > 0.5F; };
    EXPECT_TRUE(filled(42));
    EXPECT_FALSE(filled(48));
}

// The letters of the default font with a descender or an accent draw it as a contour of its own over the letter, and the edges of one part inside the other leave no line in the field.
TEST_F(FontFileTest, KeepsOverlappingContoursWholeInside) {
    const FontFile file = open(read("default"));
    const float scale = scaleFor(file, 64.0F);
    for (const char32_t character : std::u32string_view(U"\u0498\u049A\u04A2\u01FA")) {
        const std::uint32_t glyph = file.findGlyph(character);
        const std::optional<DistanceField> field = DistanceField::build(file, glyph, scale, 8);
        ASSERT_TRUE(field.has_value());
        EXPECT_GT(compare(*field, math::Polygon2D::unite(DistanceField::readOutlines(file, glyph, scale, 0.05F)), 8.0F).leastInside, 1.0F) << static_cast<int>(character);
    }
}

// Every face sizes by its em square, so a fallback font draws at the size of the face around it, and the line metrics are those of the font at that size.
TEST_F(FontFileTest, SizesEveryFaceByItsEm) {
    test::EngineFixture fixture;
    for (const std::string_view name : {"default", "noto-sans-symbols-2-regular.ttf", "fira-sans-regular.otf"}) {
        const std::vector<std::uint8_t> data = read(name);
        const FontFile file = open(data);
        const FontFile::LineMetrics& lines = file.getLineMetrics();
        const bool symbols = name == "noto-sans-symbols-2-regular.ttf";
        const int advance = file.getAdvance(file.findGlyph(symbols ? U'☀' : U'M'));
        const float em = scaleFor(file, 100.0F);

        TrueTypeFont font(fixture.engine().getGraphics(), data);
        EXPECT_NEAR(font.getAscent(100.0F), static_cast<float>(lines.ascender) * em, 0.01F) << name;
        EXPECT_NEAR(font.getLineHeight(100.0F), static_cast<float>(lines.ascender - lines.descender + lines.lineGap) * em, 0.01F) << name;
        EXPECT_NEAR(font.measure(symbols ? "\xE2\x98\x80" : "M", {.size = 100.0F}).x, static_cast<float>(advance) * em, 0.01F) << name;
    }
}

} // namespace haylen::text
