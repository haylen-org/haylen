#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "3d/graphics/TextMesher3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/TextPath3D.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Gradient.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Builds the meshes of laid out text and reads their batches, places and colors.
class TextMesher3DTest : public ::testing::Test {
  protected:
    static constexpr math::Color kRed{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    static constexpr math::Color kBlue{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F};

    [[nodiscard]] std::shared_ptr<text::FontFamily> getFamily() {
        return app.engine().getService<text::FontLibrary>().getDefaultFamily();
    }

    void build(const std::string& words, const text::Style& style, const TextMesher3D::Placement& placement = {}, std::span<const text::ColorRun> colors = {}) {
        layout = getFamily()->layout(words, style);
        mesher.buildText(*layout, style, colors, placement);
    }

    test::EngineFixture app;
    std::shared_ptr<const text::Layout> layout;
    TextMesher3D mesher{[](const graphics::VectorImage&) { return graphics::Texture(); }};
};

// The block of the text sits around its anchor with the top of its letters up, and every glyph takes four vertices that face the reader.
TEST_F(TextMesher3DTest, PlacesTheGlyphsAroundTheAnchor) {
    build("Hi", {.size = 50.0F}, {.pixelSize = 0.01F, .anchor = {0.0F, 0.0F}});
    const MeshData3D& data = mesher.getData();
    ASSERT_EQ(layout->glyphs.size(), 2U);
    ASSERT_EQ(data.positions.size(), 8U);
    ASSERT_EQ(data.indices.size(), 12U);
    ASSERT_EQ(data.submeshes.size(), 1U);

    const text::Layout::Glyph& glyph = layout->glyphs[0];
    EXPECT_TRUE(math::Vec3::approximately(data.positions[0], {glyph.position.x * 0.01F, -glyph.position.y * 0.01F, 0.0F}));
    EXPECT_TRUE(math::Vec3::approximately(data.positions[2], {(glyph.position.x + glyph.size.x) * 0.01F, -(glyph.position.y + glyph.size.y) * 0.01F, 0.0F}));
    EXPECT_EQ(data.normals[0], (math::Vec3{0.0F, 0.0F, 1.0F}));

    const math::Vec3 along = data.positions[data.indices[1]] - data.positions[data.indices[0]];
    const math::Vec3 across = data.positions[data.indices[2]] - data.positions[data.indices[0]];
    EXPECT_GT(math::Vec3::cross(along, across).z, 0.0F);

    const math::Vec3 corner = data.positions[0];
    build("Hi", {.size = 50.0F}, {.pixelSize = 0.01F, .anchor = {1.0F, 1.0F}});
    EXPECT_NEAR(mesher.getData().positions[0].x, corner.x - layout->size.x * 0.01F, 1e-5F);
    EXPECT_NEAR(mesher.getData().positions[0].y, corner.y + layout->size.y * 0.01F, 1e-5F);
}

// The shadow lies under the outline and the outline under the fill, each in one batch over the whole text, so no letter covers the one beside it.
TEST_F(TextMesher3DTest, StacksTheLayersOfPlainText) {
    build("AB", {.size = 40.0F, .color = kBlue, .outlineWidth = 2.0F, .outlineColor = kRed, .shadowOffset = {4.0F, 6.0F}, .shadowColor = math::Color::black(), .shadowBlur = 3.0F});
    const std::span<const TextMesher3D::Batch> batches = mesher.getBatches();
    ASSERT_EQ(batches.size(), 3U);
    EXPECT_GT(batches[0].look.softness, 0.0F);
    EXPECT_GT(batches[0].look.outline, 0.0F);
    EXPECT_EQ(batches[1].look.outline, batches[0].look.outline);
    EXPECT_EQ(batches[1].look.softness, 0.0F);
    EXPECT_EQ(batches[2].look.outline, 0.0F);

    const MeshData3D& data = mesher.getData();
    EXPECT_NEAR(data.positions[0].x - data.positions[8].x, 4.0F, 1e-3F);
    EXPECT_NEAR(data.positions[0].y - data.positions[8].y, -6.0F, 1e-3F);
    EXPECT_EQ(data.colors[8], kRed.getLinear());
    EXPECT_EQ(data.colors[16], kBlue.getLinear());
}

TEST_F(TextMesher3DTest, ColorsTheCharactersOfEachRun) {
    const std::array<text::ColorRun, 1> runs{{{.begin = 1, .end = 2, .color = kRed}}};
    build("abc", {.size = 20.0F, .color = kBlue}, {}, runs);
    const MeshData3D& data = mesher.getData();
    ASSERT_EQ(data.colors.size(), 12U);
    EXPECT_EQ(data.colors[0], kBlue.getLinear());
    EXPECT_EQ(data.colors[4], kRed.getLinear());
    EXPECT_EQ(data.colors[8], kBlue.getLinear());
}

// A person who asked for more contrast reads every letter inside an outline of black or white that stands out from its color, which the tint of the text leaves as it is, while an outline that already stands out keeps its color.
TEST_F(TextMesher3DTest, OutlinesTheLettersThatAskForContrast) {
    const std::array<text::ColorRun, 1> runs{{{.begin = 1, .end = 2, .color = kBlue}}};
    build("ab", {.size = 50.0F}, {.contrastOutline = 0.08F}, runs);
    ASSERT_EQ(mesher.getBatches().size(), 2U);
    EXPECT_GT(mesher.getBatches()[0].look.outline, 0.0F);
    EXPECT_EQ(mesher.getData().colors[0], math::Color::black());
    EXPECT_EQ(mesher.getData().colors[4], math::Color::white());

    build("a", {.size = 50.0F}, {.contrastOutline = 0.08F, .tint = kBlue});
    EXPECT_EQ(mesher.getData().colors[0], math::Color::white());
    EXPECT_EQ(mesher.getData().colors[4], kBlue.getLinear());

    const math::Color dark = math::Color::fromHex(0x202020FFU);
    build("a", {.size = 50.0F, .outlineWidth = 6.0F, .outlineColor = dark}, {.contrastOutline = 0.08F});
    EXPECT_EQ(mesher.getData().colors[0], dark.getLinear());

    text::RichText rich("[color=blue]a[/color]b", {.family = getFamily(), .size = 50.0F}, app.engine().getService<text::TextPlugin>().getRegistry());
    mesher.buildRichText(rich.getFrame(), {.contrastOutline = 0.08F});
    ASSERT_EQ(mesher.getBatches().size(), 2U);
    EXPECT_EQ(mesher.getData().colors[4], math::Color::black());
}

// A gradient splits every glyph along itself, from the color at the top of the line to the color at its bottom, and the pieces cover the glyph and nothing more.
TEST_F(TextMesher3DTest, SplitsGlyphsAlongTheirGradient) {
    const std::array<math::Color, 2> colors{kRed, kBlue};
    build("H", {.size = 64.0F}, {});
    const math::Box3D plain = mesher.getBox();

    text::Style style{.size = 64.0F};
    style.gradient = text::Gradient::fromColors(colors);
    build("H", style, {});
    const MeshData3D& data = mesher.getData();
    EXPECT_GT(data.positions.size(), 4U);
    EXPECT_TRUE(math::Vec3::approximately(mesher.getBox().min, plain.min, 1e-4F));
    EXPECT_TRUE(math::Vec3::approximately(mesher.getBox().max, plain.max, 1e-4F));

    const auto [low, high] = std::ranges::minmax_element(data.positions, {}, &math::Vec3::y);
    const math::Color bottom = data.colors[static_cast<std::size_t>(low - data.positions.begin())];
    const math::Color top = data.colors[static_cast<std::size_t>(high - data.positions.begin())];
    EXPECT_GT(top.r, bottom.r);
    EXPECT_LT(top.b, bottom.b);

    float area = 0.0F;
    for (std::size_t index = 0; index < data.indices.size(); index += 3) {
        const math::Vec3 corner = data.positions[data.indices[index]];
        area += math::Vec3::cross(data.positions[data.indices[index + 1]] - corner, data.positions[data.indices[index + 2]] - corner).z * 0.5F;
    }

    EXPECT_NEAR(area, (plain.max.x - plain.min.x) * (plain.max.y - plain.min.y), area * 1e-3F);
}

// Every glyph stands on the path by its middle and turns with it, the glyphs past the ends of an open path do not show, and a line under the text bends in pieces.
TEST_F(TextMesher3DTest, BendsTextAlongAPath) {
    const math::CurveFrame3D start{.position = {}, .tangent = math::Vec3::up(), .normal = {-1.0F, 0.0F, 0.0F}, .binormal = {0.0F, 0.0F, 1.0F}};
    math::CurveFrame3D end = start;
    end.position = {0.0F, 10.0F, 0.0F};
    const TextPath3D path({start, end}, 10.0F, false);
    build("AB", {.size = 100.0F}, {.pixelSize = 0.01F, .path = &path});
    ASSERT_EQ(mesher.getData().positions.size(), 8U);

    // The text runs up along the y axis with its tops toward negative x, so its baseline lies on the axis.
    const text::Layout::Glyph& glyph = layout->glyphs[0];
    EXPECT_NEAR(mesher.getData().positions[0].y, glyph.position.x * 0.01F, 1e-4F);
    EXPECT_NEAR(mesher.getData().positions[0].x, (glyph.position.y - layout->lines[0].baseline) * 0.01F, 1e-4F);

    const TextPath3D brief({start, end}, layout->size.x * 0.005F, false);
    build("AB", {.size = 100.0F}, {.pixelSize = 0.01F, .path = &brief});
    EXPECT_EQ(mesher.getData().positions.size(), 4U);
}

// Rich text draws its backgrounds first and its lines last, and a letter that the reveal has not reached keeps its vertices without alpha.
TEST_F(TextMesher3DTest, LayersRichTextAndKeepsHiddenLetters) {
    text::RichText rich("[bgcolor=red]a[/bgcolor][u]b[/u]", {.family = getFamily(), .size = 32.0F}, app.engine().getService<text::TextPlugin>().getRegistry());
    mesher.buildRichText(rich.getFrame(), {});
    const std::vector<TextMesher3D::Batch> shown(mesher.getBatches().begin(), mesher.getBatches().end());
    ASSERT_EQ(shown.size(), 3U);
    EXPECT_FALSE(shown.front().look.texture.isValid());
    EXPECT_TRUE(shown[1].look.texture.isValid());
    EXPECT_FALSE(shown.back().look.texture.isValid());

    rich.setVisibleCharacters(0);
    mesher.buildRichText(rich.getFrame(), {});
    EXPECT_TRUE(std::ranges::equal(mesher.getBatches(), shown));
    EXPECT_TRUE(std::ranges::all_of(mesher.getData().colors, [](const math::Color& color) { return color.a == 0.0F; }));
}

} // namespace haylen::graphics3d
