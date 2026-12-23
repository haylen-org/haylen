#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/text/FontFace.hpp"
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

    // A face in an em square of 100 units whose letters from A to Z are one square each.
    class SquareFace final : public FontFace {
      public:
        [[nodiscard]] Metrics getMetrics() const override {
            return {.unitsPerEm = 100, .glyphCount = 27, .ascender = 80, .descender = -20, .lineGap = 0};
        }
        [[nodiscard]] std::uint32_t findGlyph(char32_t codePoint) const override {
            return codePoint >= U'A' && codePoint <= U'Z' ? static_cast<std::uint32_t>(codePoint - U'A') + 1U : 0U;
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
    };

    [[nodiscard]] static std::vector<std::uint16_t> read(GlyphAtlas& atlas, const GlyphAtlas::Waiting& glyph) {
        const std::span<const std::uint16_t> pixels = atlas.getPixels(glyph);
        std::vector<std::uint16_t> rows;
        for (int row = 0; row < glyph.region.height; ++row) {
            const std::span<const std::uint16_t> line = pixels.subspan(static_cast<std::size_t>(row) * static_cast<std::size_t>(atlas.getWidth()), static_cast<std::size_t>(glyph.region.width));
            rows.insert(rows.end(), line.begin(), line.end());
        }

        return rows;
    }

    // The distance of a pixel of a field to the edge, in pixels.
    [[nodiscard]] static float toPixels(std::uint16_t bits) {
        return (math::HalfFloat::toFloat(bits) - 0.5F) * 2.0F * static_cast<float>(kSpread);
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

// The workers stay busy until the font reads another file, so the fields of the earlier file build only after it left. Their tasks keep that file until they end, what they built reaches nothing, and the fields of the next file build after them.
TEST_F(GlyphFieldsTest, DropsTheFieldsOfAFileThatTheFontLeft) {
    std::promise<void> leaving;
    const std::shared_future<void> left = leaving.get_future().share();
    for (std::size_t worker = 0; worker < getJobs().getWorkerCount(); ++worker) {
        getJobs().schedule([left] { left.wait(); });
    }

    const auto typesetter = std::make_shared<Typesetter>();
    typesetter->setGlyphFields(fields);
    auto face = std::make_shared<SquareFace>();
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

} // namespace haylen::text
