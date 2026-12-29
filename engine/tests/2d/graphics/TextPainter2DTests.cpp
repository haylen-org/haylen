#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <numbers>
#include <span>
#include <string>
#include <vector>

#include "2d/graphics/GpuInstance2D.hpp"
#include "2d/graphics/TextPainter2D.hpp"
#include "haylen/2d/graphics/TextPath2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/text/BitmapFont.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Gradient.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"

namespace haylen::graphics2d {

class TextPainter2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] text::RichText make(const std::string& markup, text::RichTextOptions options = {}) {
        const std::shared_ptr<text::RichTextRegistry> registry = fixture.engine().getService<text::TextPlugin>().getRegistry();
        if (!options.family) {
            options.family = fixture.engine().getService<text::FontLibrary>().getDefaultFamily();
        }

        return {markup, std::move(options), registry};
    }

    [[nodiscard]] std::vector<TextPainter2D::Batch> paint(text::RichText& richText) {
        TextPainter2D painter = makePainter();
        painter.paintRichText(richText.getFrame(), {100.0F, 50.0F}, {});
        const std::span<const TextPainter2D::Batch> batches = painter.getBatches();
        return {batches.begin(), batches.end()};
    }

    // The default font with the color emoji test font as its fallback.
    [[nodiscard]] std::shared_ptr<text::FontFamily> makeEmojiFamily() {
        auto emoji = std::make_shared<text::TrueTypeFont>(fixture.engine().getGraphics(), test::FontCollection::read("noto-color-emoji-regular.ttf"));
        return std::make_shared<text::FontFamily>(text::FontFamily::Faces{.regular = fixture.engine().getService<text::FontLibrary>().getDefaultFont(), .fallbacks = {emoji}});
    }

    // A bitmap font of the letters A and B in two cells of 8 by 8 pixels of the page.
    [[nodiscard]] static std::shared_ptr<text::Font> makeGridFont(const graphics::Texture& page) {
        return std::make_shared<text::BitmapFont>(text::BitmapFont::describeGrid({.characters = "AB", .cellWidth = 8.0F, .cellHeight = 8.0F}, page.getSize()), std::vector<graphics::Texture>{page});
    }

    [[nodiscard]] TextPainter2D makePainter() {
        return {fixture.engine().getGraphics().getWhiteTexture(), atlas};
    }

    // Reads a field of the record of a gradient at the offset the vertex layout of the gradient text program gives it.
    template <typename T> [[nodiscard]] static T at(const GpuInstance2D& record, std::size_t offset) {
        const auto bytes = std::bit_cast<std::array<std::uint8_t, sizeof(GpuInstance2D)>>(record);
        T value{};
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
        return value;
    }

    // The position along the gradient of a record at a point of the canvas, as the vertex stage takes it.
    [[nodiscard]] static float positionAlong(const GpuInstance2D& record, math::Vec2 point) {
        return point.x * at<float>(record, 0) + point.y * at<float>(record, 4) + at<float>(record, 8);
    }

    // Decodes a parameter byte the way the shaders read a signed one.
    [[nodiscard]] static int signedByte(std::uint8_t value) {
        return value < 128 ? value : value - 256;
    }

    test::EngineFixture fixture;
    VectorAtlas2D atlas{fixture.engine().getGraphics(), fixture.engine().getJobs()};
};

// A synthetic bold spreads the glyph by a share of its quad along the baseline instead of moving the edge of its field, so the gaps above and below its strokes stay as the font draws them. The outline and the bold glyph draw with the text program, and the italic glyph and the fill over the outline, which fill their shapes alone, with the program of plain glyphs.
TEST_F(TextPainter2DTest, PacksSyntheticStylesIntoTheGlyphParameters) {
    text::RichText styled = make("[b]b[/b][i]i[/i][outline=2 color=red]o[/outline]", {.size = 32.0F});
    const std::vector<TextPainter2D::Batch> batches = paint(styled);
    ASSERT_EQ(batches.size(), 2U);
    EXPECT_EQ(batches[0].program, Program2D::Text);
    ASSERT_EQ(batches[0].instances.size(), 2U);
    EXPECT_EQ(batches[1].program, Program2D::PlainText);
    ASSERT_EQ(batches[1].instances.size(), 2U);

    const GpuInstance2D& bold = batches[0].instances[1];
    const text::Font& font = *styled.getLayout().looks[0].font;
    const text::Layout::Glyph& widened = styled.getLayout().glyphs[0];
    EXPECT_NEAR(static_cast<float>(bold.parameters[1]) / 255.0F * 0.25F, 32.0F * 0.03F / widened.size.x, 0.25F / 255.0F);
    EXPECT_EQ(bold.parameters[2], 0U);
    EXPECT_EQ(bold.parameters[0], 0U);

    // Italics lean around the baseline, where their pivot sits.
    const GpuInstance2D& italic = batches[1].instances[0];
    EXPECT_EQ(signedByte(italic.parameters[2]), static_cast<int>(std::lround(0.2F * 127.0F)));
    EXPECT_EQ(italic.parameters[1], 0U);
    const text::Layout::Glyph& leaning = styled.getLayout().glyphs[1];
    EXPECT_FLOAT_EQ(italic.position[1], 50.0F + leaning.baseline);
    EXPECT_NEAR(italic.position[1] - italic.pivot[1] * italic.size[1], 50.0F + leaning.position.y, 0.001F);

    // The outline is a glyph of its own under every fill, and the fill over it has none.
    const GpuInstance2D& outline = batches[0].instances[0];
    const GpuInstance2D& outlined = batches[1].instances[1];
    EXPECT_NEAR(static_cast<float>(outline.parameters[0]) / 255.0F * 0.5F, font.toDistance(2.0F, 32.0F), 0.5F / 255.0F);
    EXPECT_EQ(outline.flash, math::Color::fromHex(0xFFFF0000U).toRgba8());
    EXPECT_EQ(outline.color >> 24U, 0U);
    EXPECT_EQ(outlined.parameters[0], 0U);
    EXPECT_EQ(outlined.flash >> 24U, 0U);
    EXPECT_FLOAT_EQ(outline.position[0], outlined.position[0]);
}

// The syntax colors of code fill the letters of each run in its color, and the letters between the runs in the color of the style.
TEST_F(TextPainter2DTest, FillsTheCharactersOfEachRunInItsColor) {
    text::Font& font = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    const text::Style style{.size = 24.0F, .color = math::Color::white()};
    const std::array<text::ColorRun, 2> runs{{{.begin = 0, .end = 2, .color = math::Color::fromHex(0xFFFF0000U)}, {.begin = 3, .end = 5, .color = math::Color::fromHex(0xFF0000FFU)}}};
    TextPainter2D painter = makePainter();
    painter.paintText(*font.layout("ifxend", style), {}, style, runs, {});
    ASSERT_EQ(painter.getBatches().size(), 1U);
    const std::vector<GpuInstance2D>& fills = painter.getBatches()[0].instances;
    ASSERT_EQ(fills.size(), 6U);

    const std::array<std::uint32_t, 6> expected{runs[0].color.toRgba8(), runs[0].color.toRgba8(), math::Color::white().toRgba8(), runs[1].color.toRgba8(), runs[1].color.toRgba8(), math::Color::white().toRgba8()};
    for (std::size_t index = 0; index < fills.size(); ++index) {
        EXPECT_EQ(fills[index].color, expected[index]) << "The glyph " << index << " took another color.";
    }
}

// An outline that reaches past the side of its glyph would cover the letter next to it if it drew with its own fill, so every outline draws first.
TEST_F(TextPainter2DTest, DrawsEveryOutlineUnderEveryFill) {
    text::Font& font = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    const text::Style style{.size = 48.0F, .color = math::Color::white(), .outlineWidth = 4.0F, .outlineColor = math::Color::black()};
    TextPainter2D painter = makePainter();
    painter.paintText(*font.layout("WAVE", style), {}, style, {}, {});
    ASSERT_EQ(painter.getBatches().size(), 2U);
    EXPECT_EQ(painter.getBatches()[1].program, Program2D::PlainText);
    const std::vector<GpuInstance2D>& outlines = painter.getBatches()[0].instances;
    const std::vector<GpuInstance2D>& fills = painter.getBatches()[1].instances;
    ASSERT_EQ(outlines.size(), 4U);
    ASSERT_EQ(fills.size(), 4U);

    for (std::size_t index = 0; index < 4; ++index) {
        const GpuInstance2D& outline = outlines[index];
        const GpuInstance2D& fill = fills[index];
        EXPECT_GT(outline.parameters[0], 0U);
        EXPECT_EQ(outline.color >> 24U, 0U);
        EXPECT_EQ(outline.flash, math::Color::black().toRgba8());
        EXPECT_EQ(fill.parameters[0], 0U);
        EXPECT_EQ(fill.color, math::Color::white().toRgba8());
        EXPECT_EQ(fill.flash, 8U) << "The fill of a glyph carries the spread of its field, which tells the vertex stage where its quad ends.";
        EXPECT_FLOAT_EQ(outline.position[0], fill.position[0]);
    }

    text::RichText rich = make("[outline=4 color=black]WAVE[/outline]", {.size = 48.0F});
    const std::vector<TextPainter2D::Batch> batches = paint(rich);
    ASSERT_EQ(batches.size(), 2U);
    ASSERT_EQ(batches[0].instances.size(), 4U);
    ASSERT_EQ(batches[1].instances.size(), 4U);

    for (std::size_t index = 0; index < 4; ++index) {
        EXPECT_GT(batches[0].instances[index].parameters[0], 0U);
        EXPECT_EQ(batches[1].instances[index].parameters[0], 0U);
    }
}

TEST_F(TextPainter2DTest, ScalesAndTintsRichTextFromItsCorner) {
    text::RichText boxed = make("[bgcolor=white]ab[/bgcolor]", {.size = 20.0F});
    TextPainter2D painter = makePainter();
    painter.paintRichText(boxed.getLayout(), {10.0F, 20.0F}, {}, {2.0F, 3.0F}, math::Color{1.0F, 1.0F, 1.0F, 0.5F});
    ASSERT_EQ(painter.getBatches().size(), 2U);
    const GpuInstance2D& background = painter.getBatches()[0].instances[0];
    const math::Rect2D& box = boxed.getLayout().boxes[0].rect;
    EXPECT_FLOAT_EQ(background.position[0], 10.0F + box.x * 2.0F);
    EXPECT_FLOAT_EQ(background.size[1], box.height * 3.0F);
    EXPECT_NEAR(static_cast<double>(background.color >> 24U), 127.5, 1.0);

    const GpuInstance2D& glyph = painter.getBatches()[1].instances[0];
    const text::Layout::Glyph& laid = boxed.getLayout().glyphs[0];
    EXPECT_FLOAT_EQ(glyph.position[1], 20.0F + laid.baseline * 3.0F);
    EXPECT_FLOAT_EQ(glyph.size[0], laid.size.x * 2.0F);
}

TEST_F(TextPainter2DTest, DrawsShadowsAndGlowsUnderTheGlyphs) {
    text::RichText lit = make("[bgcolor=#203040][glow=6 color=yellow][shadow=3,3 blur=2]g[/shadow][/glow][/bgcolor][u]u[/u]", {.size = 32.0F});
    const std::vector<TextPainter2D::Batch> batches = paint(lit);
    ASSERT_EQ(batches.size(), 4U);
    EXPECT_EQ(batches[0].program, Program2D::Sprite);
    EXPECT_EQ(batches[0].instances.size(), 1U);
    EXPECT_EQ(batches[0].instances[0].color, math::Color::fromHex(0xFF203040U).toRgba8());
    EXPECT_EQ(batches[1].program, Program2D::Text);
    ASSERT_EQ(batches[1].instances.size(), 2U);
    EXPECT_EQ(batches[2].program, Program2D::PlainText);
    ASSERT_EQ(batches[2].instances.size(), 2U);
    EXPECT_EQ(batches[3].program, Program2D::Sprite);

    const GpuInstance2D& glow = batches[1].instances[0];
    const GpuInstance2D& shadow = batches[1].instances[1];
    const GpuInstance2D& glyph = batches[2].instances[0];
    EXPECT_GT(glow.parameters[0], 0U);
    EXPECT_EQ(glow.parameters[1], 0U);
    EXPECT_GT(glow.parameters[3], 0U);
    EXPECT_EQ(glow.color >> 24U, 0U);
    EXPECT_EQ(glow.flash, math::Color::fromHex(0xFFFFFF00U).toRgba8());
    EXPECT_GT(shadow.parameters[3], 0U);
    EXPECT_FLOAT_EQ(shadow.position[0], glyph.position[0] + 3.0F);
    EXPECT_EQ(glyph.parameters[3], 0U);
}

TEST_F(TextPainter2DTest, DrawsBitmapGlyphsAsSprites) {
    const graphics::Texture page = fixture.engine().getGraphics().createTexture(graphics::Image(16, 8, math::Color::white()));
    const std::shared_ptr<text::Font> grid = makeGridFont(page);
    text::RichText pixel = make("A[b]B[/b][i]A[/i][shadow=1,1]B[/shadow]", {.family = std::make_shared<text::FontFamily>(text::FontFamily::Faces{.regular = grid}), .size = 16.0F});
    const std::vector<TextPainter2D::Batch> batches = paint(pixel);
    ASSERT_EQ(batches.size(), 1U);
    EXPECT_EQ(batches[0].program, Program2D::Sprite);
    EXPECT_EQ(batches[0].texture, page);

    // The shadow of the last glyph draws first, then every glyph, and the bold one twice.
    const std::vector<GpuInstance2D>& instances = batches[0].instances;
    ASSERT_EQ(instances.size(), 6U);
    EXPECT_EQ(instances[0].flash >> 24U, 255U);
    EXPECT_FLOAT_EQ(instances[3].position[0], instances[2].position[0] + 2.0F);
    EXPECT_EQ(signedByte(instances[4].parameters[2]), static_cast<int>(std::lround(0.2F * 127.0F)));
    EXPECT_EQ(instances[1].parameters[0], 0U);

    TextPainter2D plain = makePainter();
    const text::Style style{.size = 16.0F, .shadowOffset = {1.0F, 1.0F}, .shadowColor = math::Color::black(), .shadowBlur = 4.0F};
    plain.paintText(*grid->layout("AB", style), {}, style, {}, {});
    ASSERT_EQ(plain.getBatches().size(), 1U);
    EXPECT_EQ(plain.getBatches()[0].program, Program2D::Sprite);
    EXPECT_EQ(plain.getBatches()[0].instances[0].parameters[3], 0U);

    text::Font& field = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    TextPainter2D smooth = makePainter();
    smooth.paintText(*field.layout("AB", style), {}, style, {}, {});
    ASSERT_EQ(smooth.getBatches().size(), 2U);
    EXPECT_EQ(smooth.getBatches()[0].program, Program2D::Text);
    EXPECT_GT(smooth.getBatches()[0].instances[0].parameters[3], 0U);
    EXPECT_EQ(smooth.getBatches()[1].program, Program2D::PlainText);
    EXPECT_EQ(smooth.getBatches()[1].instances[0].parameters[3], 0U);
}

// The glyphs of a text that change between two pages draw in one batch for each page and each layer, so the text costs as many draws as it has pages, and a text on one page keeps the order of its glyphs.
TEST_F(TextPainter2DTest, GathersTheGlyphsOfEachPage) {
    graphics::Device& device = fixture.engine().getGraphics();
    const std::vector<graphics::Texture> pages{device.createTexture(graphics::Image(16, 8, math::Color::white())), device.createTexture(graphics::Image(16, 8, math::Color::white()))};
    text::BitmapFont::Description description = text::BitmapFont::describeGrid({.characters = "AB", .cellWidth = 8.0F, .cellHeight = 8.0F}, {16.0F, 8.0F});
    ASSERT_EQ(description.characters.size(), 2U);
    description.pages.resize(2);
    description.characters[1].page = 1;
    text::BitmapFont font(description, pages);

    TextPainter2D painter = makePainter();
    const text::Style style{.size = 8.0F, .shadowOffset = {1.0F, 1.0F}, .shadowColor = math::Color::black()};
    painter.paintText(*font.layout("ABABAB", style), {}, style, {}, {});
    const std::span<const TextPainter2D::Batch> batches = painter.getBatches();
    ASSERT_EQ(batches.size(), 3U);
    EXPECT_EQ(batches[0].texture, pages[0]);
    EXPECT_EQ(batches[0].instances.size(), 3U);
    EXPECT_EQ(batches[1].texture, pages[1]);
    EXPECT_EQ(batches[1].instances.size(), 6U);
    EXPECT_EQ(batches[2].texture, pages[0]);
    EXPECT_EQ(batches[2].instances.size(), 3U);
    EXPECT_LT(batches[2].instances[0].position[0], batches[2].instances[2].position[0]);
}

// A paragraph that mixes Latin and Japanese letters draws each script in one batch, however often it changes between them.
TEST_F(TextPainter2DTest, DrawsAMixedParagraphOnceForEachFont) {
    const auto japanese = std::make_shared<text::TrueTypeFont>(fixture.engine().getGraphics(), test::FontCollection::read("noto-sans-cjk-regular.otf"));
    text::FontFamily family({.regular = fixture.engine().getService<text::FontLibrary>().getDefaultFont(), .fallbacks = {japanese}});
    const text::Style style{.size = 16.0F, .maxWidth = 320.0F};
    const std::shared_ptr<const text::Layout> layout = family.layout("Haylen \u3072\u3089 2D \u306A 3D \u3089\u306A Lua \u3072 C++ \u306A\u3072 GPU \u3089 UI \u3072\u306A API", style);
    std::size_t changes = 0;
    for (std::size_t index = 1; index < layout->glyphs.size(); ++index) {
        changes += layout->looks[layout->glyphs[index].look].font != layout->looks[layout->glyphs[index - 1].look].font ? 1U : 0U;
    }

    TextPainter2D painter = makePainter();
    painter.paintText(*layout, {}, style, {}, {});
    EXPECT_GT(changes, 10U);
    EXPECT_EQ(painter.getBatches().size(), 2U);
}

// A color glyph draws the raster of its vector image through the sprite program in its own colors with the alpha of the text, its shadow is its silhouette, and it takes no outline.
TEST_F(TextPainter2DTest, DrawsColorGlyphsAsRastersInTheirOwnColors) {
    const std::shared_ptr<text::FontFamily> family = makeEmojiFamily();
    text::RichText mixed = make("A\U0001F600", {.family = family, .size = 32.0F, .color = math::Color{1.0F, 0.0F, 0.0F, 0.5F}});
    const std::vector<TextPainter2D::Batch> batches = paint(mixed);
    ASSERT_EQ(batches.size(), 2U);
    EXPECT_EQ(batches[0].program, Program2D::PlainText);
    EXPECT_EQ(batches[1].program, Program2D::Sprite);
    ASSERT_EQ(batches[1].instances.size(), 1U);
    const GpuInstance2D& emoji = batches[1].instances[0];
    EXPECT_EQ(emoji.color, math::Color(1.0F, 1.0F, 1.0F, 0.5F).toRgba8());
    EXPECT_EQ(emoji.flash, 0U);
    EXPECT_FLOAT_EQ(emoji.size[0], mixed.getLayout().glyphs[1].size.x);

    const text::Style style{.size = 32.0F, .outlineWidth = 2.0F, .outlineColor = math::Color::black(), .shadowOffset = {2.0F, 2.0F}, .shadowColor = math::Color{0.0F, 0.0F, 0.5F, 0.5F}};
    const std::shared_ptr<const text::Layout> face = family->layout("\U0001F602", style);
    TextPainter2D painter = makePainter();
    painter.paintText(*face, {}, style, {}, {.pixelsPerUnit = 3.0F, .frame = 1});
    ASSERT_EQ(painter.getBatches().size(), 1U);
    const std::vector<GpuInstance2D>& instances = painter.getBatches()[0].instances;
    ASSERT_EQ(instances.size(), 2U);
    EXPECT_EQ(instances[0].flash, math::Color(0.0F, 0.0F, 0.5F, 1.0F).toRgba8());
    EXPECT_FLOAT_EQ(instances[0].position[0], instances[1].position[0] + 2.0F);
    EXPECT_EQ(instances[1].color, math::Color::white().toRgba8());

    // A canvas of three pixels a unit takes the raster of the step that covers three times the size of the glyph.
    const text::Layout::Glyph& glyph = face->glyphs[0];
    const float scale = glyph.size.x / glyph.image.getSize().x * 3.0F;
    EXPECT_EQ(atlas.find(glyph.image, scale, 1).source.width, std::ceil(glyph.image.getSize().x * VectorAtlas2D::scaleOf(VectorAtlas2D::stepOf(scale))));
    EXPECT_EQ(painter.getBatches()[0].texture, atlas.find(glyph.image, scale, 1).texture);
}

TEST_F(TextPainter2DTest, StretchesPlainTextByTheScaleOfItsStyle) {
    const graphics::Texture page = fixture.engine().getGraphics().createTexture(graphics::Image(16, 8, math::Color::white()));
    const std::shared_ptr<text::Font> grid = makeGridFont(page);
    const text::Style style{.size = 8.0F};
    const text::Style stretched{.size = 8.0F, .scale = {2.0F, 3.0F}};
    TextPainter2D plain = makePainter();
    plain.paintText(*grid->layout("AB", style), {10.0F, 20.0F}, style, {}, {});
    TextPainter2D wide = makePainter();
    wide.paintText(*grid->layout("AB", stretched), {10.0F, 20.0F}, stretched, {}, {});

    // Every glyph grows by the scale and moves away from the position, where the anchor stays.
    const std::vector<GpuInstance2D>& before = plain.getBatches()[0].instances;
    const std::vector<GpuInstance2D>& after = wide.getBatches()[0].instances;
    ASSERT_EQ(after.size(), before.size());

    for (std::size_t index = 0; index < before.size(); ++index) {
        EXPECT_FLOAT_EQ(after[index].size[0], before[index].size[0] * 2.0F);
        EXPECT_FLOAT_EQ(after[index].size[1], before[index].size[1] * 3.0F);
        EXPECT_FLOAT_EQ(after[index].position[0] - 10.0F, (before[index].position[0] - 10.0F) * 2.0F);
        EXPECT_FLOAT_EQ(after[index].position[1] - 20.0F, (before[index].position[1] - 20.0F) * 3.0F);
    }
}

// A plain layout serves its text in every color, so its underline takes the color of each style that draws it.
TEST_F(TextPainter2DTest, DrawsTheLinesOfPlainTextInTheColorOfTheStyle) {
    text::Font& font = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    const graphics::Texture& white = fixture.engine().getGraphics().getWhiteTexture();
    for (const math::Color color : {math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}}) {
        const text::Style style{.size = 16.0F, .color = color, .underline = true};
        TextPainter2D painter = makePainter();
        painter.paintText(*font.layout("Line", style), {}, style, {}, {});
        const TextPainter2D::Batch& line = painter.getBatches().back();
        ASSERT_EQ(line.texture, white);
        ASSERT_EQ(line.instances.size(), 1U);
        EXPECT_EQ(line.instances[0].color, GpuInstance2D::make(*white.getResource(), {.color = color}).color);
    }
}

// On a display with two pixels a unit, snapped text moves as one block to the nearest pixel column and puts every baseline on the nearest pixel row.
TEST_F(TextPainter2DTest, SnapsSmallTextToWholePixels) {
    text::Font& font = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    const text::Style style{.size = 11.0F, .lineSpacing = 1.13F, .pixelSnap = true};
    const std::shared_ptr<const text::Layout> layout = font.layout("Snap\nGrid", style);
    const TextPainter2D::PixelGrid grid{.scale = {2.0F, 2.0F}};
    TextPainter2D snapped = makePainter();
    snapped.paintText(*layout, {10.3F, 20.6F}, style, {}, {}, grid);
    TextPainter2D loose = makePainter();
    loose.paintText(*layout, {10.3F, 20.6F}, style, {}, {});

    const std::vector<GpuInstance2D>& after = snapped.getBatches()[0].instances;
    const std::vector<GpuInstance2D>& before = loose.getBatches()[0].instances;
    ASSERT_EQ(after.size(), layout->glyphs.size());

    for (std::size_t index = 0; index < after.size(); ++index) {
        EXPECT_NEAR(after[index].position[0] - before[index].position[0], 0.2F, 0.0001F);
        EXPECT_FLOAT_EQ(after[index].position[1] * 2.0F, std::round(before[index].position[1] * 2.0F));
    }

    // Every centered line starts on a pixel column of its own, though a line half a pixel narrower than the block would start half a pixel in.
    const text::Style centered{.size = 11.0F, .align = text::Alignment::Center, .pixelSnap = true};
    const std::shared_ptr<const text::Layout> lines = font.layout("Snap the grid\nGrid\ni", centered);
    TextPainter2D middle = makePainter();
    middle.paintText(*lines, {10.3F, 20.6F}, centered, {}, {}, grid);
    TextPainter2D unsnapped = makePainter();
    unsnapped.paintText(*lines, {10.3F, 20.6F}, centered, {}, {});
    std::size_t line = 0;
    for (std::size_t index = 0; index < lines->glyphs.size(); ++index) {
        while (line < lines->lines.size() && lines->glyphs[index].character >= lines->lines[line].endCharacter) {
            ++line;
        }

        ASSERT_LT(line, lines->lines.size());
        const float left = 10.3F + lines->lines[line].box.x;
        EXPECT_NEAR(middle.getBatches()[0].instances[index].position[0] - unsnapped.getBatches()[0].instances[index].position[0], std::round(left * 2.0F) / 2.0F - left, 0.0001F);
    }

    // Turned text keeps its place, since no pixel row runs along its baselines.
    const text::Style turned{.size = 11.0F, .rotation = 0.5F, .pixelSnap = true};
    TextPainter2D rotated = makePainter();
    rotated.paintText(*layout, {10.3F, 20.6F}, turned, {}, {}, grid);
    TextPainter2D free = makePainter();
    free.paintText(*layout, {10.3F, 20.6F}, turned, {}, {});
    EXPECT_FLOAT_EQ(rotated.getBatches()[0].instances[0].position[0], free.getBatches()[0].instances[0].position[0]);
    EXPECT_FLOAT_EQ(rotated.getBatches()[0].instances[0].position[1], free.getBatches()[0].instances[0].position[1]);
}

// Rich text keeps to the pixels of the screen as plain text does, so a rich text and a label beside it draw the same letters at the same places on any density.
TEST_F(TextPainter2DTest, SnapsRichTextAsItSnapsPlainText) {
    const text::Style style{.size = 13.0F, .align = text::Alignment::Center, .lineSpacing = 1.13F, .pixelSnap = true};
    const std::shared_ptr<text::FontFamily> family = fixture.engine().getService<text::FontLibrary>().getDefaultFamily();
    const std::shared_ptr<const text::Layout> layout = family->layout("Harbor lights\nOld pier\nTide", style);
    text::RichText rich = make("Harbor lights\nOld pier\nTide", {.size = 13.0F, .align = text::Alignment::Center, .lineSpacing = 1.13F});
    for (const float density : {1.0F, 1.5F, 3.0F}) {
        const TextPainter2D::PixelGrid grid{.scale = {density, density}, .offset = {0.25F, 0.4F}};
        TextPainter2D plain = makePainter();
        plain.paintText(*layout, {10.3F, 20.6F}, style, {}, {}, grid);
        TextPainter2D marked = makePainter();
        marked.paintRichText(rich.getFrame(), {10.3F, 20.6F}, {}, {1.0F, 1.0F}, math::Color::white(), grid);
        ASSERT_EQ(plain.getBatches().size(), 1U);
        ASSERT_EQ(marked.getBatches().size(), 1U);
        const std::vector<GpuInstance2D>& expected = plain.getBatches()[0].instances;
        const std::vector<GpuInstance2D>& drawn = marked.getBatches()[0].instances;
        ASSERT_EQ(drawn.size(), expected.size());
        for (std::size_t index = 0; index < drawn.size(); ++index) {
            EXPECT_NEAR(drawn[index].position[0], expected[index].position[0], 0.0001F) << index << " at " << density;
            EXPECT_NEAR(drawn[index].position[1], expected[index].position[1], 0.0001F) << index << " at " << density;
            const float row = drawn[index].position[1] * density + 0.4F;
            EXPECT_NEAR(row, std::round(row), 0.001F) << index << " at " << density;
        }
    }
}

// On a fractional density the underlines of every line are as thick, start on whole pixels and keep one distance to their letters, and a letter that an effect moves still moves by less than a pixel.
TEST_F(TextPainter2DTest, DrawsTheLinesOfSnappedRichTextAlike) {
    const TextPainter2D::PixelGrid grid{.scale = {1.5F, 1.5F}};
    text::RichText lined = make("[u]Harbor[/u]\n[u]Pier[/u]\n[u]Tide[/u]\n[u]Gulls[/u]", {.size = 15.0F, .lineSpacing = 1.17F});
    TextPainter2D painter = makePainter();
    painter.paintRichText(lined.getFrame(), {10.3F, 20.6F}, {}, {1.0F, 1.0F}, math::Color::white(), grid);
    ASSERT_EQ(painter.getBatches().size(), 2U);
    const std::vector<GpuInstance2D>& glyphs = painter.getBatches()[0].instances;
    const std::vector<GpuInstance2D>& lines = painter.getBatches()[1].instances;
    ASSERT_EQ(lines.size(), 4U);
    const std::array<std::size_t, 4> starts{0, 6, 10, 14};
    for (std::size_t index = 0; index < lines.size(); ++index) {
        const float top = lines[index].position[1] * 1.5F;
        EXPECT_NEAR(top, std::round(top), 0.001F) << index;
        EXPECT_NEAR(lines[index].size[1], lines[0].size[1], 0.0001F) << index;
        EXPECT_NEAR(lines[index].position[1] - glyphs[starts[index]].position[1], lines[0].position[1] - glyphs[0].position[1], 0.0001F) << index;
    }

    text::RichText waving = make("[wave]Harbor[/wave]", {.size = 15.0F});
    waving.update(0.13F);
    TextPainter2D moved = makePainter();
    moved.paintRichText(waving.getFrame(), {10.3F, 20.6F}, {}, {1.0F, 1.0F}, math::Color::white(), grid);
    std::size_t between = 0;
    for (const GpuInstance2D& glyph : moved.getBatches()[0].instances) {
        const float row = glyph.position[1] * 1.5F;
        between += std::fabs(row - std::round(row)) > 0.01F ? 1U : 0U;
    }

    EXPECT_GT(between, 0U);
}

// The borders of a table and an underline that are thinner than a pixel of the destination draw a pixel thick around their middle, so none of them falls between two rows of pixels and is lost.
TEST_F(TextPainter2DTest, DrawsThinLinesOfRichTextAPixelThick) {
    constexpr float kDensity = 0.5F;
    text::RichText table = make("[table=2][cell border=#FFFFFF]One[/cell][cell border=#FFFFFF]Two[/cell][/table]", {.size = 15.0F});
    TextPainter2D whole = makePainter();
    whole.paintRichText(table.getFrame(), {10.3F, 20.6F}, {});
    TextPainter2D thin = makePainter();
    thin.paintRichText(table.getFrame(), {10.3F, 20.6F}, {.pixelsPerUnit = kDensity});
    ASSERT_EQ(whole.getBatches().size(), 2U);
    ASSERT_EQ(thin.getBatches().size(), 2U);
    const std::vector<GpuInstance2D>& expected = whole.getBatches()[1].instances;
    const std::vector<GpuInstance2D>& lines = thin.getBatches()[1].instances;
    ASSERT_EQ(lines.size(), expected.size());
    ASSERT_EQ(lines.size(), 8U);
    for (std::size_t index = 0; index < lines.size(); ++index) {
        for (const std::size_t axis : {std::size_t{0}, std::size_t{1}}) {
            EXPECT_GE(lines[index].size[axis], 1.0F / kDensity) << index;
            EXPECT_NEAR(lines[index].position[axis] + lines[index].size[axis] * 0.5F, expected[index].position[axis] + expected[index].size[axis] * 0.5F, 0.0001F) << index;
        }
    }
}

// A glyph with a gradient draws through the gradient text program with the record of its gradient after it, which runs from the top of its line to the bottom, so every line shows the whole gradient.
TEST_F(TextPainter2DTest, FillsGlyphsWithTheGradientOfTheirLine) {
    text::Font& font = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    const std::array<math::Color, 2> colors{math::Color::fromHex(0xFFFF0000U), math::Color::fromHex(0xFF0000FFU)};
    const text::Style style{.size = 32.0F, .color = math::Color{1.0F, 1.0F, 1.0F, 0.5F}, .gradient = text::Gradient::fromColors(colors)};
    const std::shared_ptr<const text::Layout> layout = font.layout("Ab\nCd", style);
    TextPainter2D painter = makePainter();
    painter.paintText(*layout, {100.0F, 50.0F}, style, {}, {});
    ASSERT_EQ(painter.getBatches().size(), 1U);
    EXPECT_EQ(painter.getBatches()[0].program, Program2D::GradientText);
    const std::vector<GpuInstance2D>& instances = painter.getBatches()[0].instances;
    ASSERT_EQ(instances.size(), layout->glyphs.size() * 2);

    for (std::size_t index = 0; index < layout->glyphs.size(); ++index) {
        const GpuInstance2D& glyph = instances[index * 2];
        const GpuInstance2D& record = instances[index * 2 + 1];
        const text::Layout::Line& line = layout->lines[index < 2 ? 0 : 1];
        EXPECT_EQ(glyph.color, style.color.toRgba8());
        EXPECT_NEAR(positionAlong(record, {100.0F + line.box.x, 50.0F + line.box.y}), 0.0F, 0.0001F);
        EXPECT_NEAR(positionAlong(record, {100.0F + line.box.getRight(), 50.0F + line.box.getBottom()}), 1.0F, 0.0001F);
        EXPECT_EQ(at<std::uint32_t>(record, 12), colors[0].toRgba8());
        EXPECT_EQ(at<std::uint32_t>(record, 16), colors[1].toRgba8());
        EXPECT_EQ(at<std::uint32_t>(record, 24), colors[1].toRgba8());
        EXPECT_EQ(at<std::uint16_t>(record, 28), 0U);
        EXPECT_EQ(at<std::uint16_t>(record, 30), 65535U);
        EXPECT_EQ(at<std::uint16_t>(record, 34), 65535U);
    }
}

// The position along a gradient follows the text as it turns and stretches, so the gradient keeps its place in the letters.
TEST_F(TextPainter2DTest, TurnsAndStretchesTheGradientWithTheText) {
    text::Font& font = *fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    const std::array<math::Color, 2> colors{math::Color::white(), math::Color::black()};
    const text::Style style{.size = 32.0F, .gradient = text::Gradient::fromColors(colors, 0.0F), .anchor = {0.5F, 0.5F}, .rotation = 0.7F, .scale = {2.0F, 0.5F}};
    const std::shared_ptr<const text::Layout> layout = font.layout("Wide", style);
    TextPainter2D painter = makePainter();
    painter.paintText(*layout, {300.0F, 200.0F}, style, {}, {});
    const GpuInstance2D& record = painter.getBatches()[0].instances[1];

    // clang-format off
    const auto place = [&](math::Vec2 local) {
        const math::Vec2 scaled = (local - layout->size * style.anchor) * style.scale;
        return math::Vec2{300.0F + scaled.x * std::cos(0.7F) - scaled.y * std::sin(0.7F), 200.0F + scaled.x * std::sin(0.7F) + scaled.y * std::cos(0.7F)};
    };
    // clang-format on
    const math::Rect2D& box = layout->lines[0].box;
    EXPECT_NEAR(positionAlong(record, place({box.x, box.y})), 0.0F, 0.0001F);
    EXPECT_NEAR(positionAlong(record, place({box.x, box.getBottom()})), 0.0F, 0.0001F);
    EXPECT_NEAR(positionAlong(record, place(box.getCenter())), 0.5F, 0.0001F);
    EXPECT_NEAR(positionAlong(record, place({box.getRight(), box.y})), 1.0F, 0.0001F);
}

// Rich text fills the glyphs of a gradient tag with it, over their outlines and beside plain glyphs, while bitmap glyphs keep their color.
TEST_F(TextPainter2DTest, FillsTheGlyphsOfAGradientTag) {
    text::RichText tagged = make("[outline=2][gradient=#FF0000,#0000FF offsets=0.2,0.6]G[/gradient][/outline]x", {.size = 32.0F});
    const std::vector<TextPainter2D::Batch> batches = paint(tagged);
    ASSERT_EQ(batches.size(), 3U);
    EXPECT_EQ(batches[0].program, Program2D::Text);
    EXPECT_EQ(batches[0].instances.size(), 1U);
    EXPECT_EQ(batches[1].program, Program2D::GradientText);
    ASSERT_EQ(batches[1].instances.size(), 2U);
    EXPECT_EQ(at<std::uint16_t>(batches[1].instances[1], 28), static_cast<std::uint16_t>(0.2F * 65535.0F + 0.5F));
    EXPECT_EQ(at<std::uint16_t>(batches[1].instances[1], 30), static_cast<std::uint16_t>(0.6F * 65535.0F + 0.5F));
    EXPECT_EQ(batches[2].program, Program2D::PlainText);
    EXPECT_EQ(batches[2].instances.size(), 1U);

    const graphics::Texture page = fixture.engine().getGraphics().createTexture(graphics::Image(16, 8, math::Color::white()));
    const std::shared_ptr<text::Font> grid = makeGridFont(page);
    const std::array<math::Color, 2> colors{math::Color::white(), math::Color::black()};
    const text::Style style{.size = 16.0F, .gradient = text::Gradient::fromColors(colors)};
    TextPainter2D pixel = makePainter();
    pixel.paintText(*grid->layout("AB", style), {}, style, {}, {});
    ASSERT_EQ(pixel.getBatches().size(), 1U);
    EXPECT_EQ(pixel.getBatches()[0].program, Program2D::Sprite);
    EXPECT_EQ(pixel.getBatches()[0].instances.size(), 2U);
}

// Every glyph on a path sits with the middle of its baseline on the path and turns by its direction there, lifted by the distance toward its top, so a glyph moves with the path and never bends.
TEST_F(TextPainter2DTest, TurnsEveryGlyphOnAPathByItsDirection) {
    const graphics::Texture page = fixture.engine().getGraphics().createTexture(graphics::Image(16, 8, math::Color::white()));
    const std::shared_ptr<text::Font> grid = makeGridFont(page);
    const text::Style style{.size = 8.0F};
    const std::shared_ptr<const text::Layout> layout = grid->layout("AB", style);
    const std::array<math::Vec2, 2> down{math::Vec2{0.0F, 0.0F}, math::Vec2{0.0F, 100.0F}};
    TextPath2D path(down);
    path.setDistance(2.0F);
    TextPainter2D painter = makePainter();
    painter.paintTextOnPath(*layout, path, style, {}, {});

    // A path down the canvas turns the glyphs a quarter turn, and the tops of the glyphs, which point toward negative y in the layout, point toward positive x.
    const std::vector<GpuInstance2D>& glyphs = painter.getBatches()[0].instances;
    ASSERT_EQ(glyphs.size(), layout->glyphs.size());
    for (std::size_t index = 0; index < glyphs.size(); ++index) {
        EXPECT_NEAR(glyphs[index].rotation, std::numbers::pi_v<float> * 0.5F, 0.0001F);
        EXPECT_NEAR(glyphs[index].position[0], 2.0F, 0.0001F);
        EXPECT_NEAR(glyphs[index].position[1], layout->glyphs[index].position.x, 0.0001F);
        EXPECT_FLOAT_EQ(glyphs[index].size[0], layout->glyphs[index].size.x);
    }
}

// The glyphs whose middle falls past the ends of an open path do not draw, while a closed path takes them around.
TEST_F(TextPainter2DTest, HidesGlyphsPastTheEndsOfAnOpenPath) {
    const graphics::Texture page = fixture.engine().getGraphics().createTexture(graphics::Image(16, 8, math::Color::white()));
    const std::shared_ptr<text::Font> grid = makeGridFont(page);
    const text::Style style{.size = 8.0F};
    const std::shared_ptr<const text::Layout> layout = grid->layout("AB", style);
    const std::array<math::Vec2, 2> line{math::Vec2{0.0F, 0.0F}, math::Vec2{10.0F, 0.0F}};
    const std::array<math::Vec2, 3> triangle{math::Vec2{0.0F, 0.0F}, math::Vec2{10.0F, 0.0F}, math::Vec2{0.0F, 2.0F}};
    // clang-format off
    const auto count = [&](const TextPath2D& path) {
        TextPainter2D painter = makePainter();
        painter.paintTextOnPath(*layout, path, style, {}, {});
        return painter.getBatches().empty() ? std::size_t{0} : painter.getBatches()[0].instances.size();
    };
    // clang-format on

    TextPath2D open(line);
    EXPECT_EQ(count(open), 1U);

    open.setAlignment(TextPath2D::Alignment::End);
    EXPECT_EQ(count(open), 1U);

    open.setOffset(20.0F);
    EXPECT_EQ(count(open), 0U);

    EXPECT_EQ(count(TextPath2D(triangle, true)), 2U);
}

// An underline on a path draws one piece along each line of the path that it covers, turned with that line.
TEST_F(TextPainter2DTest, DrawsTheLinesOfTextOnAPathAlongEachLineOfThePath) {
    const graphics::Texture page = fixture.engine().getGraphics().createTexture(graphics::Image(16, 8, math::Color::white()));
    const std::shared_ptr<text::Font> grid = makeGridFont(page);
    const text::Style style{.size = 8.0F, .underline = true};
    const std::shared_ptr<const text::Layout> layout = grid->layout("ABAB", style);
    const std::array<math::Vec2, 3> corner{math::Vec2{0.0F, 0.0F}, math::Vec2{20.0F, 0.0F}, math::Vec2{20.0F, 40.0F}};
    TextPainter2D painter = makePainter();
    painter.paintTextOnPath(*layout, TextPath2D(corner), style, {}, {});

    const TextPainter2D::Batch& underline = painter.getBatches().back();
    ASSERT_EQ(underline.texture, fixture.engine().getGraphics().getWhiteTexture());
    ASSERT_EQ(underline.instances.size(), 2U);
    EXPECT_FLOAT_EQ(underline.instances[0].rotation, 0.0F);
    EXPECT_NEAR(underline.instances[1].rotation, std::numbers::pi_v<float> * 0.5F, 0.0001F);
    EXPECT_NEAR(underline.instances[0].size[0] + underline.instances[1].size[0], layout->size.x, 0.0001F);

    // The line lies below the baseline by the same depth along both lines, which is down the canvas on the first and toward negative x on the second.
    const float depth = underline.instances[0].position[1];
    EXPECT_GT(depth, 0.0F);
    EXPECT_NEAR(underline.instances[1].position[0], 20.0F - depth, 0.0001F);
    EXPECT_NEAR(underline.instances[1].position[1], 0.0F, 0.0001F);
}

// A ring that grows from nothing is far shorter than its text at first, and the underline goes around it once instead of a million times.
TEST_F(TextPainter2DTest, DrawsTheLineOfTextAtMostOnceAroundAClosedPath) {
    const graphics::Texture page = fixture.engine().getGraphics().createTexture(graphics::Image(16, 8, math::Color::white()));
    const std::shared_ptr<text::Font> grid = makeGridFont(page);
    const text::Style style{.size = 8.0F, .underline = true};
    const std::shared_ptr<const text::Layout> layout = grid->layout("ABAB", style);
    const std::array<math::Vec2, 4> ring{math::Vec2{0.0F, 0.0F}, math::Vec2{1e-6F, 0.0F}, math::Vec2{1e-6F, 1e-6F}, math::Vec2{0.0F, 1e-6F}};
    TextPainter2D painter = makePainter();
    painter.paintTextOnPath(*layout, TextPath2D(ring, true), style, {}, {});

    // The first and the last piece may share the line that the underline starts in.
    const TextPainter2D::Batch& underline = painter.getBatches().back();
    EXPECT_GE(underline.instances.size(), 4U);
    EXPECT_LE(underline.instances.size(), 5U);
}

} // namespace haylen::graphics2d
