#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <future>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/text/FontFace.hpp"
#include "haylen/text/FontFormat.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "haylen/text/Typesetter.hpp"
#include "math/HalfFloat.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"
#include "text/DistanceField.hpp"
#include "text/FontFile.hpp"
#include "text/GlyphAtlas.hpp"
#include "text/GlyphFields.hpp"

namespace haylen::text {

// Draws glyphs through fields of its own, which only the test fills.
class GlyphFieldsTest : public ::testing::Test {
  protected:
    static constexpr int kSpread = 8;

    // A face in an em square of 100 units whose characters, so many from the first one on, are one square each.
    class SquareFace final : public FontFace {
      public:
        SquareFace(char32_t firstCharacter, std::uint32_t characterCount) noexcept : first(firstCharacter), count(characterCount) {}

        [[nodiscard]] Metrics getMetrics() const override {
            return {.unitsPerEm = 100, .glyphCount = count + 1, .ascender = 80, .descender = -20, .lineGap = 0};
        }
        [[nodiscard]] std::uint32_t findGlyph(char32_t codePoint) const override {
            return codePoint >= first && codePoint < first + count ? static_cast<std::uint32_t>(codePoint - first) + 1U : 0U;
        }
        [[nodiscard]] Glyph measure(std::uint32_t) const override {
            return {.advance = 100, .left = 0, .bottom = 0, .right = 100, .top = 100, .colored = false};
        }
        void drawOutline(std::uint32_t, Pen& pen) const override {
            pen.moveTo({0.0F, 0.0F});
            pen.lineTo({0.0F, 100.0F});
            pen.lineTo({100.0F, 100.0F});
            pen.lineTo({100.0F, 0.0F});
        }
        void paint(std::uint32_t, int, int, std::span<std::uint8_t>) const override {}

      private:
        char32_t first;
        std::uint32_t count;
    };

    [[nodiscard]] static std::vector<std::uint16_t> read(GlyphAtlas& atlas, const GlyphAtlas::Waiting& glyph) {
        const std::span<const std::uint16_t> pixels = atlas.getPixels(glyph);
        std::vector<std::uint16_t> rows;
        for (int row = 0; row < glyph.region.height; ++row) {
            const std::span<const std::uint16_t> line = pixels.subspan(static_cast<std::size_t>(row) * static_cast<std::size_t>(atlas.getStride(glyph)), static_cast<std::size_t>(glyph.region.width));
            rows.insert(rows.end(), line.begin(), line.end());
        }

        return rows;
    }

    // The distance of a pixel of a field to the edge, in pixels.
    [[nodiscard]] static float toPixels(std::uint16_t bits) {
        return (math::HalfFloat::toFloat(bits) - 0.5F) * 2.0F * static_cast<float>(kSpread);
    }

    static constexpr char32_t kFirstIdeograph = 0x4E00;
    static constexpr std::uint32_t kIdeographs = 400;

    // The frames of a screen after which the pages of the one before it may go.
    static constexpr int kRestingFrames = 3;

    // A font whose glyphs are so large that a page holds 49 of them, drawn by the fields of the test.
    [[nodiscard]] std::unique_ptr<TrueTypeFont> makeLargeFont() {
        const auto typesetter = std::make_shared<Typesetter>();
        typesetter->setGlyphFields(fields);
        return std::make_unique<TrueTypeFont>(fixture.engine().getGraphics(), FontFormat::Decoded{.bytes = {}, .face = std::make_shared<SquareFace>(kFirstIdeograph, kIdeographs)}, TrueTypeFont::Options{.bakeSize = 256.0F}, typesetter);
    }

    // The characters from the first one on as UTF-8, three bytes each.
    [[nodiscard]] static std::string write(std::uint32_t first, std::uint32_t count) {
        std::string text;
        for (char32_t character = kFirstIdeograph + first; character < kFirstIdeograph + first + count; ++character) {
            text += static_cast<char>(0xE0U | (character >> 12U));
            text += static_cast<char>(0x80U | ((character >> 6U) & 0x3FU));
            text += static_cast<char>(0x80U | (character & 0x3FU));
        }

        return text;
    }

    // Draws a layout in a frame of its own, and tells whether every glyph had a place inside a page that holds its field.
    [[nodiscard]] bool draw(TrueTypeFont& font, const Layout& layout) {
        fields->beginFrame(fixture.engine().getFrameComposer());
        font.sync();
        bool whole = !layout.glyphs.empty();
        for (const Layout::Glyph& glyph : layout.glyphs) {
            const Font::Place place = font.place(glyph);
            whole = whole && place.page != nullptr && place.source.width > 256.0F && place.source.getRight() <= static_cast<float>(place.page->getWidth()) && place.source.getBottom() <= static_cast<float>(place.page->getHeight());
        }

        fields->prepare(fixture.engine().getFrameComposer());
        return whole && fixture.frameUntil([this] { return !fields->isWaiting(); });
    }

    // The memory of the pages that the font still has, with the copies that it keeps.
    [[nodiscard]] static std::size_t countBytes(const TrueTypeFont& font) {
        std::size_t bytes = 0;
        for (std::size_t index = 0; index < font.getPageCount(); ++index) {
            try {
                const graphics::Texture& page = font.getPage(index);
                bytes += static_cast<std::size_t>(page.getWidth()) * static_cast<std::size_t>(page.getHeight()) * sizeof(std::uint16_t) * 2U;
            } catch (const std::out_of_range&) {
                continue;
            }
        }

        return bytes;
    }

    [[nodiscard]] core::JobSystem& getJobs() {
        return fixture.engine().getJobs();
    }

    test::EngineFixture fixture;
    std::shared_ptr<GlyphFields> fields = std::make_shared<GlyphFields>(getJobs());
};

// The first picture of a glyph stands where its exact field comes, with its edge in the same place, so only its corners sharpen. The last letters draw a part of themselves as a contour over the rest.
TEST_F(GlyphFieldsTest, SharpensAGlyphInItsPlace) {
    const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
    std::optional<FontFile> opened = FontFile::read(std::vector<std::uint8_t>(data.begin(), data.end()));
    ASSERT_TRUE(opened.has_value());
    const auto file = std::make_shared<const FontFile>(std::move(*opened));
    const float scale = 48.0F / static_cast<float>(file->getUnitsPerEm());
    GlyphAtlas atlas(fixture.engine().getGraphics(), file, scale, kSpread, 512, fields);
    for (const char32_t character : std::u32string_view(U"SphinxQuartz&@8Og\u0498\u049A\u04A2\u01FA")) {
        const std::uint32_t glyph = file->findGlyph(character);
        const std::optional<DistanceField> box = DistanceField::measure(*file, glyph, scale, kSpread);
        ASSERT_TRUE(box.has_value());
        static_cast<void>(atlas.add(glyph, *box));
    }

    fields->fill(atlas);
    const std::vector<GlyphAtlas::Waiting> waiting = atlas.getWaiting();
    ASSERT_GT(waiting.size(), 10U);
    std::vector<std::vector<std::uint16_t>> pictures;
    for (const GlyphAtlas::Waiting& glyph : waiting) {
        pictures.push_back(read(atlas, glyph));
    }

    ASSERT_TRUE(fixture.frameUntil([this] { return !fields->isWaiting(); }));
    for (std::size_t index = 0; index < waiting.size(); ++index) {
        const std::optional<DistanceField> exact = DistanceField::build(*file, waiting[index].glyph, scale, kSpread);
        ASSERT_TRUE(exact.has_value());
        EXPECT_EQ(read(atlas, waiting[index]), exact->distances);

        float total = 0.0F;
        float strayed = 0.0F;
        for (std::size_t pixel = 0; pixel < exact->distances.size(); ++pixel) {
            const float first = toPixels(pictures[index][pixel]);
            const float last = toPixels(exact->distances[pixel]);
            total += std::abs(first - last);
            strayed = (first >= 0.0F) == (last >= 0.0F) ? strayed : std::max(strayed, std::abs(last));
        }

        EXPECT_LT(total / static_cast<float>(exact->distances.size()), 0.15F) << waiting[index].glyph;
        EXPECT_LT(strayed, 0.25F) << waiting[index].glyph;
    }
}

// The first and the last glyph of a page change in one frame, and the GPU takes those two and never the page between them. Neighbors on one shelf share a region.
TEST_F(GlyphFieldsTest, SendsOnlyTheGlyphsThatChanged) {
    std::optional<FontFile> opened = FontFile::read(FontFormat::Decoded{.bytes = {}, .face = std::make_shared<SquareFace>(kFirstIdeograph, kIdeographs)});
    ASSERT_TRUE(opened.has_value());
    const auto file = std::make_shared<const FontFile>(std::move(*opened));
    constexpr float kScale = 0.48F;
    graphics::Device& device = fixture.engine().getGraphics();
    GlyphAtlas atlas(device, file, kScale, kSpread, 1024, fields);
    constexpr std::uint32_t kGlyphs = 200;
    for (std::uint32_t glyph = 1; glyph <= kGlyphs; ++glyph) {
        const std::optional<DistanceField> box = DistanceField::measure(*file, glyph, kScale, kSpread);
        ASSERT_TRUE(box.has_value());
        static_cast<void>(atlas.add(glyph, *box));
    }

    const std::vector<GlyphAtlas::Waiting> places = atlas.getWaiting();
    fields->fill(atlas);
    ASSERT_TRUE(fixture.frameUntil([this] { return !fields->isWaiting(); }));
    atlas.upload();
    std::vector<gpu::Device::ImageWrite> writes;
    static_cast<void>(device.gatherUploads(writes));
    device.finishUploads();

    // clang-format off
    const auto send = [&](std::initializer_list<std::size_t> glyphs) {
        for (const std::size_t glyph : glyphs) {
            atlas.markChanged(places[glyph]);
        }

        atlas.upload();
        writes.clear();
        const std::size_t bytes = device.gatherUploads(writes);
        device.finishUploads();
        return bytes;
    };
    // clang-format on
    const auto glyphBytes = static_cast<std::size_t>(places.front().region.width) * static_cast<std::size_t>(places.front().region.height) * sizeof(std::uint16_t);
    EXPECT_EQ(send({0, kGlyphs - 1}), 2 * glyphBytes);
    ASSERT_EQ(writes.size(), 2U);
    EXPECT_EQ(writes.front().region, places.front().region);
    EXPECT_EQ(writes.back().region, places.back().region);

    EXPECT_LT(send({0, 1, 2}), 4 * glyphBytes);
    EXPECT_EQ(writes.size(), 1U);
}

// The workers stay busy until the font reads another file, so the fields of the earlier file build only after it left. Their tasks keep that file until they end, what they built reaches nothing, and the fields of the next file build after them.
TEST_F(GlyphFieldsTest, DropsTheFieldsOfAFileThatTheFontLeft) {
    std::promise<void> leaving;
    const std::shared_future<void> left = leaving.get_future().share();
    for (std::size_t worker = 0; worker < getJobs().getWorkerCount(); ++worker) {
        getJobs().schedule([left] { left.wait(); });
    }

    const auto typesetter = std::make_shared<Typesetter>();
    typesetter->setGlyphFields(fields);
    auto face = std::make_shared<SquareFace>(U'A', 26);
    const std::weak_ptr<const FontFace> earlier = face;
    TrueTypeFont font(fixture.engine().getGraphics(), {.bytes = {}, .face = std::move(face)}, {}, typesetter);
    static_cast<void>(font.layout("ABCDEFGHIJKLMNOPQRSTUVWXYZ", {.size = 48.0F}));
    font.sync();
    fields->prepare(fixture.engine().getFrameComposer());
    const bool building = fields->isWaiting();

    font.replace({.bytes = test::FontCollection::read("fira-sans-regular.otf")});
    const bool waiting = fields->isWaiting();
    const bool kept = !earlier.expired();
    static_cast<void>(font.layout("ABCDEFGHIJKLMNOPQRSTUVWXYZ", {.size = 48.0F}));
    fields->prepare(fixture.engine().getFrameComposer());
    leaving.set_value();
    EXPECT_TRUE(building);
    EXPECT_FALSE(waiting);
    EXPECT_TRUE(kept);
    EXPECT_TRUE(fixture.frameUntil([this, &earlier] { return earlier.expired() && !fields->isWaiting(); }));
    fixture.frames(1);
}

// A reader who goes through hundreds of characters keeps the memory within its bound, since the pages that drew longest ago go. A text that comes back draws whole again without a new layout, its glyphs in new places.
TEST_F(GlyphFieldsTest, LetsGoOfThePagesThatDrewLongestAgo) {
    fields = std::make_shared<GlyphFields>(getJobs(), GlyphFields::kLeastBudget);
    const std::unique_ptr<TrueTypeFont> font = makeLargeFont();
    const std::shared_ptr<const Layout> first = font->layout(write(0, 40), {.size = 24.0F});
    ASSERT_TRUE(draw(*font, *first));

    for (std::uint32_t screen = 1; screen < 10; ++screen) {
        const std::shared_ptr<const Layout> shown = font->layout(write(screen * 40, 40), {.size = 24.0F});
        for (int frame = 0; frame < kRestingFrames; ++frame) {
            ASSERT_TRUE(draw(*font, *shown)) << screen;
        }

        EXPECT_LE(countBytes(*font), GlyphFields::kLeastBudget) << screen;
    }

    EXPECT_THROW(static_cast<void>(font->getPage(0)), std::out_of_range);
    EXPECT_EQ(font->layout(write(0, 40), {.size = 24.0F}), first);
    for (int frame = 0; frame < kRestingFrames; ++frame) {
        EXPECT_TRUE(draw(*font, *first));
    }

    EXPECT_LE(countBytes(*font), GlyphFields::kLeastBudget);
}

// A screen that shows more characters than the bound holds keeps every one of them, frame after frame, on the same pages.
TEST_F(GlyphFieldsTest, KeepsEveryPageThatTheScreenShows) {
    fields = std::make_shared<GlyphFields>(getJobs(), GlyphFields::kLeastBudget);
    const std::unique_ptr<TrueTypeFont> font = makeLargeFont();
    const std::shared_ptr<const Layout> screen = font->layout(write(0, 200), {.size = 24.0F});
    ASSERT_TRUE(draw(*font, *screen));
    const std::size_t pages = font->getPageCount();
    EXPECT_GT(countBytes(*font), GlyphFields::kLeastBudget);

    for (int frame = 0; frame < 5; ++frame) {
        EXPECT_TRUE(draw(*font, *screen));
    }

    EXPECT_EQ(font->getPageCount(), pages);
}

// The buffers that drew the glyphs of a screen grew to its largest glyph, so they go once the text rests, and the next glyphs draw as before.
TEST_F(GlyphFieldsTest, LetsGoOfItsBuffersOnceNoGlyphComes) {
    const std::unique_ptr<TrueTypeFont> font = makeLargeFont();
    const std::shared_ptr<const Layout> screen = font->layout(write(0, 40), {.size = 24.0F});
    ASSERT_TRUE(draw(*font, *screen));
    EXPECT_TRUE(fields->keepsPainters());
    for (std::uint64_t frame = 0; frame <= GlyphFields::kPainterFrames; ++frame) {
        ASSERT_TRUE(draw(*font, *screen));
    }

    EXPECT_FALSE(fields->keepsPainters());
    EXPECT_TRUE(draw(*font, *font->layout(write(40, 40), {.size = 24.0F})));
}

// A device short of memory keeps only the pages of the screen that shows, and a screen that comes back draws whole.
TEST_F(GlyphFieldsTest, LetsGoOfThePagesThatNothingShowsWhenMemoryRunsShort) {
    const std::unique_ptr<TrueTypeFont> font = makeLargeFont();
    const std::shared_ptr<const Layout> first = font->layout(write(0, 100), {.size = 24.0F});
    const std::shared_ptr<const Layout> second = font->layout(write(200, 100), {.size = 24.0F});
    ASSERT_TRUE(draw(*font, *first));
    for (int frame = 0; frame < kRestingFrames; ++frame) {
        ASSERT_TRUE(draw(*font, *second));
    }

    const std::size_t both = countBytes(*font);
    fields->releaseUnshown();
    const std::size_t shown = countBytes(*font);
    EXPECT_LT(shown, both);
    EXPECT_GT(shown, 0U);
    EXPECT_FALSE(fields->keepsPainters());
    EXPECT_TRUE(draw(*font, *second));
    EXPECT_EQ(countBytes(*font), shown);
    EXPECT_TRUE(draw(*font, *first));
}

// The bound follows the memory of the device within its limits, and a device that does not tell its memory takes the usual one.
TEST_F(GlyphFieldsTest, BoundsThePagesByTheMemoryOfTheDevice) {
    constexpr std::uint64_t kGigabyte = std::uint64_t{1024} * 1024U * 1024U;
    EXPECT_EQ(GlyphFields::chooseBudget(0), GlyphFields::kUsualBudget);
    EXPECT_EQ(GlyphFields::chooseBudget(kGigabyte), GlyphFields::kLeastBudget);
    EXPECT_EQ(GlyphFields::chooseBudget(8U * kGigabyte), std::size_t{128} * 1024U * 1024U);
    EXPECT_EQ(GlyphFields::chooseBudget(64U * kGigabyte), GlyphFields::kMostBudget);
}

} // namespace haylen::text
