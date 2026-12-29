#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>
#include <vector>

#include "2d/graphics/StrokeBuilder2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Mesh2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/VectorExpectations.hpp"

namespace haylen::graphics2d {

// Builds strokes one pixel to the unit and reads back their sections, the four vertices each cross section adds.
class StrokeBuilder2DTest : public ::testing::Test {
  protected:
    void build(std::span<const math::Vec2> points, const Stroke2D& stroke, math::Vec2 textureSize = {1.0F, 1.0F}) {
        builder.build(points, stroke, 1.0F, textureSize, {});
    }

    [[nodiscard]] std::size_t sections() const {
        return builder.getVertices().size() / 4;
    }

    [[nodiscard]] math::Vec2 at(std::size_t section, std::size_t lane) const {
        const GpuVertex2D& vertex = builder.getVertices()[section * 4 + lane];
        return {vertex.position[0], vertex.position[1]};
    }

    [[nodiscard]] float alpha(std::size_t section, std::size_t lane) const {
        return static_cast<float>(builder.getVertices()[section * 4 + lane].color >> 24U) / 255.0F;
    }

    [[nodiscard]] float u(std::size_t section) const {
        return builder.getVertices()[section * 4].uv[0];
    }

    StrokeBuilder2D builder;
    const std::array<math::Vec2, 2> line{{{0.0F, 0.0F}, {100.0F, 0.0F}}};
    const std::array<math::Vec2, 3> corner{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}}};
};

TEST_F(StrokeBuilder2DTest, FadesTheEdgesAndButtEndsOverOnePixel) {
    build(line, {.width = 10.0F});
    ASSERT_EQ(sections(), 4U);
    EXPECT_EQ(builder.getIndices().size(), 3U * 18U);

    // The core stops half a pixel inside the edge and the outer vertices fade half a pixel past it, across the line and past each end.
    test::VectorExpectations::expectNear(at(1, 0), {0.0F, 5.5F});
    test::VectorExpectations::expectNear(at(1, 1), {0.0F, 4.5F});
    test::VectorExpectations::expectNear(at(1, 2), {0.0F, -4.5F});
    test::VectorExpectations::expectNear(at(1, 3), {0.0F, -5.5F});
    test::VectorExpectations::expectNear(at(0, 1), {-0.5F, 4.5F});
    test::VectorExpectations::expectNear(at(3, 1), {100.5F, 4.5F});
    EXPECT_FLOAT_EQ(alpha(1, 0), 0.0F);
    EXPECT_FLOAT_EQ(alpha(1, 1), 1.0F);
    EXPECT_FLOAT_EQ(alpha(0, 1), 0.0F);

    // A line thinner than a pixel keeps no core and fades by the share of the pixel it covers.
    build(line, {.width = 0.5F});
    test::VectorExpectations::expectNear(at(1, 1), {0.0F, 0.0F});
    test::VectorExpectations::expectNear(at(1, 0), {0.0F, 1.0F});
    EXPECT_NEAR(alpha(1, 1), 0.5F, 0.01F);
}

TEST_F(StrokeBuilder2DTest, ExtendsSquareCapsAndRoundsRoundCaps) {
    build(line, {.width = 10.0F, .cap = Stroke2D::Cap::Square});
    ASSERT_EQ(sections(), 6U);
    test::VectorExpectations::expectNear(at(1, 1), {-5.0F, 4.5F});
    test::VectorExpectations::expectNear(at(0, 1), {-5.5F, 4.5F});
    test::VectorExpectations::expectNear(at(5, 1), {105.5F, 4.5F});

    build(line, {.width = 10.0F, .cap = Stroke2D::Cap::Round});
    ASSERT_GT(sections(), 6U);
    test::VectorExpectations::expectNear(at(0, 0), {-5.5F, 0.0F});
    test::VectorExpectations::expectNear(at(0, 1), {-4.5F, 0.0F});
    test::VectorExpectations::expectNear(at(sections() - 1, 3), {105.5F, 0.0F});

    for (std::size_t section = 0; section < sections(); ++section) {
        EXPECT_NEAR((at(section, 0) - (section < sections() / 2 ? line[0] : line[1])).getLength(), 5.5F, 1e-3F) << section;
    }
}

TEST_F(StrokeBuilder2DTest, JoinsTurnsWithMitersBevelsAndArcs) {
    // A right angle mitres at the square root of two of the half width, with the inner corner on the side the stroke turns to.
    build(corner, {.width = 10.0F});
    ASSERT_EQ(sections(), 5U);
    test::VectorExpectations::expectNear(at(2, 1), {95.5F, 4.5F});
    test::VectorExpectations::expectNear(at(2, 2), {104.5F, -4.5F});
    test::VectorExpectations::expectNear(at(2, 3), {105.5F, -5.5F});

    build(corner, {.width = 10.0F, .join = Stroke2D::Join::Bevel});
    ASSERT_EQ(sections(), 6U);
    test::VectorExpectations::expectNear(at(2, 2), {100.0F, -4.5F});
    test::VectorExpectations::expectNear(at(3, 2), {104.5F, 0.0F});
    test::VectorExpectations::expectNear(at(2, 1), at(3, 1));

    build(corner, {.width = 10.0F, .join = Stroke2D::Join::Round});
    ASSERT_GT(sections(), 6U);

    for (std::size_t section = 2; section + 2 < sections(); ++section) {
        EXPECT_NEAR((at(section, 2) - corner[1]).getLength(), 4.5F, 1e-3F) << section;
    }

    // A miter longer than the limit becomes a bevel.
    const std::array<math::Vec2, 3> sharp{{{0.0F, 0.0F}, {100.0F, 0.0F}, {0.0F, 10.0F}}};
    build(sharp, {.width = 10.0F});
    EXPECT_EQ(sections(), 6U);
    build(sharp, {.width = 10.0F, .miterLimit = 100.0F});
    EXPECT_EQ(sections(), 5U);
}

// The inner corner of a sharp turn stays within its shorter segment at the outer edge of the fade too, so a needle-thin triangle of a thin or a sub-pixel stroke never folds its fade past its points into slivers that draw as dots.
TEST_F(StrokeBuilder2DTest, KeepsTheFadeOfSharpTurnsWithinTheirSegments) {
    const std::array<math::Vec2, 3> needle{math::Vec2{0.0F, 0.0F}, math::Vec2{100.0F, 1.0F}, math::Vec2{100.0F, -1.0F}};
    for (const float width : {2.0F, 0.5F}) {
        build(needle, {.width = width, .join = Stroke2D::Join::Round, .closed = true});

        for (const GpuVertex2D& vertex : builder.getVertices()) {
            EXPECT_LE(vertex.position[0], 100.0F + width * 0.5F + 1.0F) << width;
            EXPECT_GE(vertex.position[0], -width * 0.5F - 1.0F) << width;
        }
    }
}

TEST_F(StrokeBuilder2DTest, ClosesPathsWithoutASeam) {
    const std::array<math::Vec2, 5> square{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}, {0.0F, 0.0F}}};
    build(square, {.width = 4.0F, .closed = true});
    ASSERT_EQ(sections(), 5U);

    for (std::size_t lane = 0; lane < 4; ++lane) {
        test::VectorExpectations::expectNear(at(0, lane), at(4, lane));
    }

    EXPECT_FLOAT_EQ(u(0), 0.0F);
    EXPECT_FLOAT_EQ(u(4), 1.0F);

    for (std::size_t section = 0; section < sections(); ++section) {
        EXPECT_FLOAT_EQ(alpha(section, 1), 1.0F);
    }

    // Two points cannot close and draw as an open line.
    build(line, {.width = 4.0F, .closed = true});
    EXPECT_EQ(sections(), 4U);
}

TEST_F(StrokeBuilder2DTest, BlendsWidthsAndColorsAndRunsTexturesAlong) {
    const std::array<float, 3> widths{2.0F, 10.0F, 20.0F};
    const std::array<math::Color, 3> colors{math::Color::fromHex(0xFFFF0000U), math::Color::fromHex(0xFF00FF00U), math::Color::fromHex(0xFF0000FFU)};
    build(corner, {.widths = widths, .colors = colors});
    test::VectorExpectations::expectNear(at(1, 1), {0.0F, 0.5F});
    EXPECT_EQ(builder.getVertices()[1 * 4 + 1].color, colors[0].toRgba8());
    EXPECT_EQ(builder.getVertices()[2 * 4 + 1].color, colors[1].toRgba8());
    test::VectorExpectations::expectNear(at(3, 1), {100.0F - 9.5F, 100.0F});

    // Stretched textures span the length once, and tiled ones repeat every width times the aspect of the texture, or every given length.
    build(line, {.width = 10.0F, .textureMode = Stroke2D::TextureMode::Stretch});
    EXPECT_FLOAT_EQ(u(2), 1.0F);
    build(line, {.width = 10.0F, .textureMode = Stroke2D::TextureMode::Tile}, {32.0F, 16.0F});
    EXPECT_FLOAT_EQ(u(2), 5.0F);
    build(line, {.width = 10.0F, .textureMode = Stroke2D::TextureMode::Tile, .textureLength = 25.0F}, {32.0F, 16.0F});
    EXPECT_FLOAT_EQ(u(2), 4.0F);
}

TEST_F(StrokeBuilder2DTest, SplitsDashesAlongTheWholeLength) {
    const std::array<float, 2> pattern{10.0F, 10.0F};
    build(line, {.width = 2.0F, .dashes = pattern});
    ASSERT_EQ(sections(), 5U * 4U);
    test::VectorExpectations::expectNear(at(1, 1), {0.0F, 0.5F});
    test::VectorExpectations::expectNear(at(2, 1), {10.0F, 0.5F});
    test::VectorExpectations::expectNear(at(5, 1), {20.0F, 0.5F});
    EXPECT_EQ(builder.getIndices().size(), 5U * 3U * 18U);

    // An odd pattern repeats to pair up, and the offset moves into the pattern.
    const std::array<float, 1> single{10.0F};
    build(line, {.width = 2.0F, .dashes = single, .dashOffset = 15.0F});
    ASSERT_EQ(sections(), 5U * 4U);
    test::VectorExpectations::expectNear(at(1, 1), {5.0F, 0.5F});
    test::VectorExpectations::expectNear(at(sections() - 2, 1), {95.0F, 0.5F});

    // Dashes of no length draw the dots of their round caps, and nothing with butt caps.
    const std::array<float, 2> dots{0.0F, 20.0F};
    build(line, {.width = 6.0F, .cap = Stroke2D::Cap::Round, .dashes = dots});
    EXPECT_GT(sections(), 0U);
    test::VectorExpectations::expectNear((at(0, 0) + at(sections() / 5 - 1, 3)) * 0.5F, {0.0F, 0.0F});
    build(line, {.width = 6.0F, .dashes = dots});
    EXPECT_EQ(sections(), 0U);
}

TEST_F(StrokeBuilder2DTest, DropsTheEndOfADashThatRoundsOntoThePointBesideIt) {
    // The end of the first dash lies a ten millionth past the turn, which the coordinates near 1000 round onto the turn itself.
    const std::array<math::Vec2, 3> turn{{{1000.0F, 1000.0F}, {1000.5F, 1000.0F}, {1000.5F, 1001.0F}}};
    const std::array<float, 2> pattern{0.5000001F, 0.25F};
    build(turn, {.width = 0.2F, .dashes = pattern});
    EXPECT_GT(sections(), 0U);
    for (const GpuVertex2D& vertex : builder.getVertices()) {
        EXPECT_TRUE(std::isfinite(vertex.position[0]) && std::isfinite(vertex.position[1]));
    }
}

TEST_F(StrokeBuilder2DTest, RejectsStrokesThatCannotDraw) {
    const std::array<float, 1> oneWidth{2.0F};
    EXPECT_THROW(build(line, {.widths = oneWidth}), std::invalid_argument);
    EXPECT_THROW(build(line, {.width = -1.0F}), std::invalid_argument);
    EXPECT_THROW(build(line, {.width = std::numeric_limits<float>::infinity()}), std::invalid_argument);
    EXPECT_THROW(build(line, {.miterLimit = 0.5F}), std::invalid_argument);
    const std::array<float, 2> nothing{0.0F, 0.0F};
    EXPECT_THROW(build(line, {.dashes = nothing}), std::invalid_argument);
    const std::array<float, 2> tiny{0.0001F, 0.0001F};
    EXPECT_THROW(build(line, {.dashes = tiny}), std::invalid_argument);

    const std::array<math::Vec2, 2> broken{{{4.0F, 4.0F}, {std::nanf(""), 4.0F}}};
    EXPECT_THROW(build(broken, {}), std::invalid_argument);

    // Points that repeat leave nothing to draw.
    const std::array<math::Vec2, 2> same{{{4.0F, 4.0F}, {4.0F, 4.0F}}};
    build(same, {});
    EXPECT_EQ(sections(), 0U);
}

// Lines, polylines and the outlines of rectangles draw as strokes of the mesh program, with four vertices for every cross section and no sprite, so their edges fade like the edges of strokes, a line thinner than a pixel still draws and a polyline covers its turns once.
TEST(StrokeDraw2DTest, DrawsLinesPolylinesAndOutlinesAsStrokes) {
    test::EngineFixture fixture;
    const std::array<math::Vec2, 3> turn{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}}};
    // clang-format off
    const auto render = [&fixture](const std::function<void(Renderer2D&)>& draw) {
        return test::FrameRenderer::renderOnce(fixture, [&draw](core::Engine& engine) {
            engine.getService<haylen::graphics2d::Renderer2D>().beginScreen();
            draw(engine.getService<haylen::graphics2d::Renderer2D>());
        });
    };
    // clang-format on

    // A line has a section at each end and one that fades past each end.
    const Renderer2D::Stats line = render([](Renderer2D& renderer) { renderer.drawLine({0.0F, 0.0F}, {100.0F, 40.0F}, 0.3F, math::Color::white()); });
    EXPECT_EQ(line.sprites, 0U);
    EXPECT_EQ(line.vertices, 16U);
    EXPECT_EQ(line.drawCalls, 1U);

    // A polyline turns in one mitered section, and the outline of a rectangle is one closed stroke of four mitered corners.
    EXPECT_EQ(render([&turn](Renderer2D& renderer) { renderer.drawPolyline(turn, 4.0F, math::Color::white()); }).vertices, 20U);
    const Renderer2D::Stats outline = render([](Renderer2D& renderer) { renderer.drawRectOutline({0.0F, 0.0F, 100.0F, 60.0F}, 4.0F, math::Color::white()); });
    EXPECT_EQ(outline.sprites, 0U);
    EXPECT_EQ(outline.vertices, 20U);

    // A band that fills the rectangle draws as one wide line, and a thickness of 0 draws nothing.
    EXPECT_EQ(render([](Renderer2D& renderer) { renderer.drawRectOutline({0.0F, 0.0F, 10.0F, 4.0F}, 3.0F, math::Color::white()); }).vertices, 16U);
    EXPECT_EQ(render([](Renderer2D& renderer) { renderer.drawLine({0.0F, 0.0F}, {10.0F, 0.0F}, 0.0F, math::Color::white()); }).vertices, 0U);
}

TEST(Mesh2DTest, DeformsKeptVerticesAndDrawsThemWithoutAllocating) {
    Mesh2D grid = Mesh2D::grid({}, 4, 2, {10.0F, 20.0F, 40.0F, 20.0F});
    EXPECT_EQ(grid.getVertices().size(), 15U);
    EXPECT_EQ(grid.getIndices().size(), 4U * 2U * 6U);
    EXPECT_EQ(grid.getBounds(), (math::Rect2D{10.0F, 20.0F, 40.0F, 20.0F}));
    EXPECT_EQ(grid.getVertices()[14].uv, math::Vec2(1.0F, 1.0F));

    std::vector<float> positions(30);
    grid.readPositions(positions);
    EXPECT_FLOAT_EQ(positions[2], 20.0F);

    for (std::size_t index = 1; index < positions.size(); index += 2) {
        positions[index] += 5.0F;
    }

    grid.setPositions(positions);
    EXPECT_EQ(grid.getBounds(), (math::Rect2D{10.0F, 25.0F, 40.0F, 20.0F}));
    const std::array<float, 2> moved{0.0F, 0.0F};
    grid.setPositions(moved, 14);
    EXPECT_EQ(grid.getVertices()[14].position, math::Vec2(0.0F, 0.0F));
    EXPECT_THROW(grid.setPositions(moved, 15), std::out_of_range);
    EXPECT_THROW(grid.setIndices({0, 1}), std::invalid_argument);
    EXPECT_THROW(grid.setIndices({0, 1, 15}), std::invalid_argument);
    EXPECT_EQ(grid.getIndices().size(), 48U);
    EXPECT_THROW(static_cast<void>(Mesh2D::grid({}, 0, 2, {})), std::invalid_argument);

    test::EngineFixture fixture;
    Camera2D camera;
    const std::array<math::Vec2, 4> path{{{0.0F, 0.0F}, {200.0F, 40.0F}, {80.0F, 160.0F}, {300.0F, 220.0F}}};
    const std::array<float, 2> pattern{30.0F, 12.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(camera);
        engine.getService<haylen::graphics2d::Renderer2D>().drawMesh(grid, {.transform = math::Transform2D::compose({5.0F, 5.0F}, 0.5F, {2.0F, 2.0F})});
        engine.getService<haylen::graphics2d::Renderer2D>().drawStroke(path, {.width = 12.0F, .join = Stroke2D::Join::Round, .cap = Stroke2D::Cap::Round, .dashes = pattern});
    }));
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().drawCalls, 1U);
    const test::AllocationTracker tracker;
    fixture.frames(5);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::graphics2d
