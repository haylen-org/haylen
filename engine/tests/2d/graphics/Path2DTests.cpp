#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "2d/graphics/Canvas2D.hpp"
#include "2d/graphics/PathTessellation2D.hpp"
#include "2d/graphics/PolygonMesh2D.hpp"
#include "2d/graphics/RendererState2D.hpp"
#include "2d/graphics/StrokeBuilder2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics2d {

// Reads the coverage that the triangles of a path give a point, from 0 outside to 255 inside, as the GPU interpolates the alpha of their vertices.
class PathCoverage2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static float coverage(const PathTessellation2D::Triangles& triangles, haylen::math::Vec2 point) {
        float found = 0.0F;
        for (std::size_t index = 0; index + 2 < triangles.indices.size(); index += 3) {
            const GpuVertex2D& a = triangles.vertices[triangles.indices[index]];
            const GpuVertex2D& b = triangles.vertices[triangles.indices[index + 1]];
            const GpuVertex2D& c = triangles.vertices[triangles.indices[index + 2]];
            const haylen::math::Vec2 pa{a.position[0], a.position[1]};
            const haylen::math::Vec2 pb{b.position[0], b.position[1]};
            const haylen::math::Vec2 pc{c.position[0], c.position[1]};
            const float area = haylen::math::Vec2::cross(pb - pa, pc - pa);
            if (std::fabs(area) < 1.0e-9F) {
                continue;
            }

            const float u = haylen::math::Vec2::cross(pb - point, pc - point) / area;
            const float v = haylen::math::Vec2::cross(pc - point, pa - point) / area;
            const float w = 1.0F - u - v;
            if (u >= -1.0e-5F && v >= -1.0e-5F && w >= -1.0e-5F) {
                found = std::max(found, u * static_cast<float>(a.color >> 24U) + v * static_cast<float>(b.color >> 24U) + w * static_cast<float>(c.color >> 24U));
            }
        }

        return found;
    }

    // A star of five points drawn in one outline that crosses itself, whose middle the outline winds around twice.
    [[nodiscard]] static Path2D star() {
        Path2D path;
        for (int corner = 0; corner < 5; ++corner) {
            const float angle = -haylen::math::Math::kHalfPi + static_cast<float>(corner * 2) * haylen::math::Math::kTau / 5.0F;
            const haylen::math::Vec2 point = haylen::math::Vec2{std::cos(angle), std::sin(angle)} * 100.0F;
            if (corner == 0) {
                path.moveTo(point);
            } else {
                path.lineTo(point);
            }
        }

        path.close();
        return path;
    }

    // Adds a closed square and an open curve beside it.
    static void addSquareAndCurve(Path2D& path) {
        path.moveTo({0.0F, 0.0F});
        path.lineTo({10.0F, 0.0F});
        path.lineTo({10.0F, 10.0F});
        path.lineTo({0.0F, 10.0F});
        path.close();
        path.moveTo({20.0F, 0.0F});
        path.quadraticTo({30.0F, 10.0F}, {40.0F, 0.0F});
    }

    PolygonMesh2D polygons;
    StrokeBuilder2D strokes;
};

// Every line of a curve or an arc stays within the tolerance of it, and the outline ends on the exact end of the command.
TEST(PathCommand2DTest, FlattensCurvesAndArcsWithinTheTolerance) {
    Path2D path;
    path.arc({0.0F, 0.0F}, 100.0F, 0.0F, haylen::math::Math::kTau);
    path.close();
    Path2D::Outlines outlines;
    path.flatten(0.25F, outlines);
    ASSERT_EQ(outlines.counts.size(), 1U);
    EXPECT_EQ(outlines.closed[0], 1U);
    EXPECT_GT(outlines.counts[0], 30U);
    EXPECT_LT(outlines.counts[0], 80U);

    for (std::size_t index = 0; index < outlines.points.size(); ++index) {
        const haylen::math::Vec2 point = outlines.points[index];
        const haylen::math::Vec2 next = outlines.points[(index + 1) % outlines.points.size()];
        EXPECT_NEAR(point.getLength(), 100.0F, 0.001F);
        EXPECT_LE(100.0F - ((point + next) * 0.5F).getLength(), 0.25F);
    }

    // A positive sweep turns clockwise on the screen, where y grows downward, from the x axis toward the y axis.
    path.clear();
    path.arc({0.0F, 0.0F}, 10.0F, 0.0F, haylen::math::Math::kHalfPi);
    path.flatten(0.25F, outlines);
    EXPECT_NEAR(outlines.points.back().x, 0.0F, 0.0001F);
    EXPECT_NEAR(outlines.points.back().y, 10.0F, 0.0001F);

    const haylen::math::Vec2 start{0.0F, 0.0F};
    const haylen::math::Vec2 first{30.0F, 120.0F};
    const haylen::math::Vec2 second{170.0F, -80.0F};
    const haylen::math::Vec2 end{200.0F, 40.0F};
    path.clear();
    path.moveTo(start);
    path.cubicTo(first, second, end);
    path.flatten(0.25F, outlines);
    ASSERT_EQ(outlines.counts.size(), 1U);
    EXPECT_EQ(outlines.closed[0], 0U);
    EXPECT_EQ(outlines.points.back(), end);

    for (int sample = 0; sample <= 1000; ++sample) {
        const float t = static_cast<float>(sample) / 1000.0F;
        const float u = 1.0F - t;
        const haylen::math::Vec2 curve = start * (u * u * u) + first * (3.0F * u * u * t) + second * (3.0F * u * t * t) + end * (t * t * t);
        float nearest = 1.0e9F;
        for (std::size_t index = 0; index + 1 < outlines.points.size(); ++index) {
            const haylen::math::Vec2 a = outlines.points[index];
            const haylen::math::Vec2 b = outlines.points[index + 1];
            const float along = std::clamp(haylen::math::Vec2::dot(curve - a, b - a) / (b - a).getLengthSquared(), 0.0F, 1.0F);
            nearest = std::min(nearest, haylen::math::Vec2::distance(curve, a + (b - a) * along));
        }

        EXPECT_LE(nearest, 0.25F) << t;
    }

    path.clear();
    path.moveTo(start);
    path.quadraticTo({100.0F, 200.0F}, {200.0F, 0.0F});
    path.flatten(0.25F, outlines);
    EXPECT_NEAR(outlines.points[outlines.points.size() / 2].y, 100.0F, 0.5F);
    EXPECT_EQ(outlines.points.back(), (haylen::math::Vec2{200.0F, 0.0F}));
}

// A circle closes at its first point whatever its radius, its center, its start and its direction, so its edges turn one way all around and the closing edge never runs back over the first one.
TEST(PathCommand2DTest, ClosesWholeTurnsAtTheirFirstPoint) {
    Path2D path;
    Path2D::Outlines outlines;
    for (const haylen::math::Vec2 center : {haylen::math::Vec2{0.0F, 0.0F}, haylen::math::Vec2{420.0F, 150.0F}}) {
        for (const float direction : {1.0F, -1.0F}) {
            for (int size = 1; size <= 200; ++size) {
                const float radius = static_cast<float>(size) * 0.37F;
                path.clear();
                path.arc(center, radius, static_cast<float>(size % 7), direction * haylen::math::Math::kTau);
                path.close();
                path.flatten(0.25F, outlines);
                ASSERT_EQ(outlines.counts.size(), 1U) << radius;

                const std::size_t count = outlines.points.size();
                int turned = 0;
                for (std::size_t index = 0; index < count; ++index) {
                    const haylen::math::Vec2 corner = outlines.points[(index + 1) % count];
                    const haylen::math::Vec2 before = corner - outlines.points[index];
                    const haylen::math::Vec2 after = outlines.points[(index + 2) % count] - corner;
                    turned += haylen::math::Vec2::cross(before, after) * direction > 0.0F ? 1 : 0;
                }

                EXPECT_EQ(turned, static_cast<int>(count)) << radius;
            }
        }
    }
}

// A line after a close starts a new outline at the start of the one that closed, an arc joins the point before it with a line, an outline without a line drops, and commands without a point to continue from or with values that cannot draw throw.
TEST(PathCommand2DTest, StartsOutlinesClosesThemAndRejectsMisuse) {
    Path2D path;
    EXPECT_THROW(path.lineTo({1.0F, 1.0F}), std::logic_error);
    EXPECT_THROW(path.close(), std::logic_error);
    EXPECT_THROW(path.moveTo({std::nanf(""), 0.0F}), std::invalid_argument);
    EXPECT_THROW(path.arc({0.0F, 0.0F}, -1.0F, 0.0F, 1.0F), std::invalid_argument);
    EXPECT_TRUE(path.empty());

    path.moveTo({0.0F, 0.0F});
    path.lineTo({10.0F, 0.0F});
    path.lineTo({10.0F, 10.0F});
    path.lineTo({0.0F, 0.0F});
    path.close();
    path.lineTo({-10.0F, 0.0F});
    path.moveTo({50.0F, 50.0F});
    path.moveTo({100.0F, 0.0F});
    path.arc({100.0F, 20.0F}, 10.0F, 0.0F, haylen::math::Math::kPi);
    Path2D::Outlines outlines;
    path.flatten(1.0F, outlines);

    ASSERT_EQ(outlines.counts.size(), 3U);
    EXPECT_EQ(outlines.counts[0], 3U) << "The closed outline drops the point that returns to its start.";
    EXPECT_EQ(outlines.closed[0], 1U);
    EXPECT_EQ(outlines.counts[1], 2U);
    EXPECT_EQ(outlines.points[3], (haylen::math::Vec2{0.0F, 0.0F}));
    EXPECT_EQ(outlines.closed[1], 0U);
    EXPECT_EQ(outlines.points[5], (haylen::math::Vec2{100.0F, 0.0F}));
    EXPECT_NEAR(outlines.points[6].x, 110.0F, 0.0001F);
    EXPECT_NEAR(outlines.points[6].y, 20.0F, 0.0001F);
    EXPECT_THROW(path.flatten(0.0F, outlines), std::invalid_argument);

    const Path2D copy = path;
    EXPECT_EQ(copy.getVerbs().size(), path.getVerbs().size());
    EXPECT_NE(&copy.getTessellation(), &path.getTessellation());
}

// The rule decides what crossings and overlaps fill: a star that crosses itself and two circles wound alike fill their middle by the nonzero rule and leave it empty by the even-odd rule, while a circle wound the other way cuts a hole by both.
TEST_F(PathCoverage2DTest, FillsByTheNonZeroAndTheEvenOddRules) {
    Path2D path = star();
    PathTessellation2D& tessellation = path.getTessellation();
    EXPECT_FLOAT_EQ(coverage(tessellation.getFill(path, haylen::math::Polygon2D::FillRule::NonZero, 1.0F, polygons), {0.0F, 0.0F}), 255.0F);
    EXPECT_FLOAT_EQ(coverage(tessellation.getFill(path, haylen::math::Polygon2D::FillRule::NonZero, 1.0F, polygons), {0.0F, -80.0F}), 255.0F);
    EXPECT_FLOAT_EQ(coverage(tessellation.getFill(path, haylen::math::Polygon2D::FillRule::EvenOdd, 1.0F, polygons), {0.0F, 0.0F}), 0.0F);
    EXPECT_FLOAT_EQ(coverage(tessellation.getFill(path, haylen::math::Polygon2D::FillRule::EvenOdd, 1.0F, polygons), {0.0F, -80.0F}), 255.0F);

    for (const float sweep : {haylen::math::Math::kTau, -haylen::math::Math::kTau}) {
        Path2D rings;
        rings.arc({0.0F, 0.0F}, 50.0F, 0.0F, haylen::math::Math::kTau);
        rings.close();
        rings.arc({0.0F, 0.0F}, 20.0F, 0.0F, sweep);
        rings.close();
        const bool opposite = sweep < 0.0F;
        EXPECT_FLOAT_EQ(coverage(rings.getTessellation().getFill(rings, haylen::math::Polygon2D::FillRule::NonZero, 1.0F, polygons), {0.0F, 0.0F}), opposite ? 0.0F : 255.0F) << sweep;
        EXPECT_FLOAT_EQ(coverage(rings.getTessellation().getFill(rings, haylen::math::Polygon2D::FillRule::EvenOdd, 1.0F, polygons), {0.0F, 0.0F}), 0.0F) << sweep;
        EXPECT_FLOAT_EQ(coverage(rings.getTessellation().getFill(rings, haylen::math::Polygon2D::FillRule::EvenOdd, 1.0F, polygons), {35.0F, 0.0F}), 255.0F) << sweep;
    }
}

// The fill stops half a pixel inside every edge and fades to nothing half a pixel outside it, along the outline, the holes and the edges that crossings make, at every scale.
TEST_F(PathCoverage2DTest, FadesEveryEdgeOverOnePixel) {
    Path2D square;
    square.moveTo({0.0F, 0.0F});
    square.lineTo({10.0F, 0.0F});
    square.lineTo({10.0F, 10.0F});
    square.lineTo({0.0F, 10.0F});
    square.close();
    for (const float pixel : {0.5F, 1.0F, 2.0F}) {
        const PathTessellation2D::Triangles& fill = square.getTessellation().getFill(square, haylen::math::Polygon2D::FillRule::NonZero, pixel, polygons);
        EXPECT_NEAR(coverage(fill, {5.0F, 0.0F}), 127.5F, 1.0F) << pixel;
        EXPECT_NEAR(coverage(fill, {5.0F, pixel * 0.25F}), 191.25F, 1.0F) << pixel;
        EXPECT_FLOAT_EQ(coverage(fill, {5.0F, pixel * 0.5F}), 255.0F) << pixel;
        EXPECT_FLOAT_EQ(coverage(fill, {5.0F, -pixel * 0.5F - 0.001F}), 0.0F) << pixel;
    }

    // The inner pentagon of the star is the edge of the hole that the even-odd rule cuts, and its top edge crosses the y axis at the radius times the cosine of 72 degrees.
    Path2D path = star();
    const float edge = -100.0F * std::cos(haylen::math::Math::kTau / 5.0F);
    const PathTessellation2D::Triangles& fill = path.getTessellation().getFill(path, haylen::math::Polygon2D::FillRule::EvenOdd, 1.0F, polygons);
    EXPECT_NEAR(coverage(fill, {0.0F, edge}), 127.5F, 2.0F);
    EXPECT_NEAR(coverage(fill, {0.0F, edge - 0.5F}), 255.0F, 2.0F) << "The fill resolves on a grid of 64 steps per pixel.";
    EXPECT_NEAR(coverage(fill, {0.0F, edge + 0.5F}), 0.0F, 2.0F);

    // The fill maps the bounds of the path onto the texture.
    for (const GpuVertex2D& vertex : fill.vertices) {
        EXPECT_NEAR(vertex.uv[0], (vertex.position[0] + 95.1F) / 190.2F, 0.01F);
    }
}

// A camera that zooms resolves the outlines of a path once in each step of a quarter of an octave, while the edges stay one pixel wide in every frame, and the frames within a step allocate nothing.
TEST_F(PathCoverage2DTest, KeepsAFillOverAStepOfAZoom) {
    Path2D path = star();
    PathTessellation2D& tessellation = path.getTessellation();
    const float top = -100.0F * std::cos(haylen::math::Math::kTau / 5.0F);
    for (int frame = 0; frame <= 120; ++frame) {
        const float pixel = std::exp2(static_cast<float>(frame) / 120.0F);
        const PathTessellation2D::Triangles& fill = tessellation.getFill(path, haylen::math::Polygon2D::FillRule::EvenOdd, pixel, polygons);
        EXPECT_NEAR(coverage(fill, {0.0F, top}), 127.5F, 3.0F) << pixel;
        EXPECT_NEAR(coverage(fill, {0.0F, top - pixel * 0.25F}), 191.25F, 3.0F) << pixel;
        EXPECT_NEAR(coverage(fill, {0.0F, top + pixel * 0.5F}), 0.0F, 3.0F) << pixel;
        for (const GpuVertex2D& vertex : fill.vertices) {
            EXPECT_NEAR(vertex.uv[0], (vertex.position[0] + 95.1F) / 190.2F, 0.01F);
        }
    }

    EXPECT_EQ(tessellation.getBuildCount(), 5U) << "The octave holds four steps, and its end starts the fifth.";

    const test::AllocationTracker tracker;
    static_cast<void>(tessellation.getFill(path, haylen::math::Polygon2D::FillRule::EvenOdd, 1.9F, polygons));
    static_cast<void>(tessellation.getFill(path, haylen::math::Polygon2D::FillRule::EvenOdd, 1.8F, polygons));
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(tessellation.getBuildCount(), 5U);
}

// Every outline strokes on its own, closed where the path closes it, and the stroke builds again only when the commands, the pixel or the look change, so drawing the same path again allocates nothing, also after its commands are given again.
TEST_F(PathCoverage2DTest, StrokesEveryOutlineAndKeepsItsTriangles) {
    Path2D path;
    addSquareAndCurve(path);
    const std::array<float, 2> dashes{4.0F, 2.0F};
    const Stroke2D solid{.width = 4.0F, .join = Stroke2D::Join::Round};
    PathTessellation2D& tessellation = path.getTessellation();
    const PathTessellation2D::Triangles& stroke = tessellation.getStroke(path, solid, 1.0F, {1.0F, 1.0F}, strokes);
    EXPECT_FLOAT_EQ(coverage(stroke, {5.0F, 0.0F}), 255.0F);
    EXPECT_FLOAT_EQ(coverage(stroke, {0.0F, 5.0F}), 255.0F) << "The closing edge strokes too.";
    EXPECT_FLOAT_EQ(coverage(stroke, {5.0F, 5.0F}), 0.0F);
    EXPECT_FLOAT_EQ(coverage(stroke, {30.0F, 5.0F}), 255.0F);
    EXPECT_FLOAT_EQ(coverage(stroke, {15.0F, 0.0F}), 0.0F) << "Two outlines never join.";

    const std::vector<GpuVertex2D> before = stroke.vertices;
    {
        const test::AllocationTracker tracker;
        static_cast<void>(tessellation.getStroke(path, solid, 1.0F, {1.0F, 1.0F}, strokes));
        static_cast<void>(tessellation.getFill(path, haylen::math::Polygon2D::FillRule::NonZero, 1.0F, polygons));
        const std::size_t built = tracker.getTotal();
        path.clear();
        addSquareAndCurve(path);
        static_cast<void>(tessellation.getFill(path, haylen::math::Polygon2D::FillRule::NonZero, 1.0F, polygons));
        static_cast<void>(tessellation.getStroke(path, solid, 1.0F, {1.0F, 1.0F}, strokes));
        EXPECT_EQ(tracker.getTotal(), built);
    }

    const test::AllocationTracker again;
    static_cast<void>(tessellation.getStroke(path, solid, 1.0F, {1.0F, 1.0F}, strokes));
    EXPECT_EQ(again.getTotal(), 0U);

    Stroke2D dashed = solid;
    dashed.dashes = dashes;
    EXPECT_GT(tessellation.getStroke(path, dashed, 1.0F, {1.0F, 1.0F}, strokes).vertices.size(), before.size());
    EXPECT_FLOAT_EQ(coverage(tessellation.getStroke(path, dashed, 1.0F, {1.0F, 1.0F}, strokes), {5.0F, 0.0F}), 0.0F) << "The gap of the dash pattern falls there.";
    EXPECT_NE(tessellation.getStroke(path, solid, 2.0F, {1.0F, 1.0F}, strokes).vertices[0].position[1], before[0].position[1]);

    Stroke2D perPoint = solid;
    const std::array<float, 2> widths{1.0F, 2.0F};
    perPoint.widths = widths;
    EXPECT_THROW(static_cast<void>(tessellation.getStroke(path, perPoint, 1.0F, {1.0F, 1.0F}, strokes)), std::invalid_argument);
}

// A tinted mesh takes the color with the coverage of each vertex as its alpha, lands where the transform places it and keeps the texture coordinates of its vertices, since render targets keep their top row first as textures do.
TEST(PathDraw2DTest, TintsAndPlacesTheTrianglesOfAPath) {
    test::EngineFixture fixture;
    RendererState2D state{fixture.engine().getGraphics(), fixture.engine().getJobs(), fixture.engine().getFrameComposer(), fixture.engine().getService<haylen::graphics2d::Renderer2D>()};
    state.pixelRect = {0.0F, 0.0F, 100.0F, 100.0F};
    state.visibleRect = {0.0F, 0.0F, 100.0F, 100.0F};
    state.openCanvas({.kind = Canvas2D::Kind::Screen, .viewSize = {100.0F, 100.0F}});
    const std::array<GpuVertex2D, 3> vertices{GpuVertex2D{{0.0F, 0.0F}, {0.0F, 0.25F}, 0xFFFFFFFFU}, GpuVertex2D{{10.0F, 0.0F}, {1.0F, 0.25F}, 0x80FFFFFFU}, GpuVertex2D{{0.0F, 10.0F}, {0.0F, 1.0F}, 0x00FFFFFFU}};
    const std::array<std::uint32_t, 3> indices{0, 1, 2};
    const haylen::graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(8, 8);

    state.addTintedMesh(target.getTexture(), vertices, indices, haylen::math::Color{1.0F, 0.0F, 0.0F, 0.5F}, haylen::math::Transform2D::compose({50.0F, 20.0F}, 0.0F, {2.0F, 2.0F}), {});
    ASSERT_EQ(state.vertices.size(), 3U);
    EXPECT_FLOAT_EQ(state.vertices[1].position[0], 70.0F);
    EXPECT_FLOAT_EQ(state.vertices[1].position[1], 20.0F);
    EXPECT_EQ(state.vertices[0].color, 0x800000FFU);
    EXPECT_EQ(state.vertices[1].color, 0x400000FFU);
    EXPECT_EQ(state.vertices[2].color, 0x000000FFU);
    EXPECT_FLOAT_EQ(state.vertices[0].uv[1], 0.25F);

    // A blend that takes premultiplied colors fades the color with the coverage too.
    state.addTintedMesh(target.getTexture(), vertices, indices, haylen::math::Color{0.5F, 0.0F, 0.0F, 0.5F}, {}, {.blend = haylen::graphics::BlendMode::Type::Premultiplied});
    ASSERT_EQ(state.vertices.size(), 6U);
    EXPECT_EQ(state.vertices[3].color, 0x80000080U);
    EXPECT_EQ(state.vertices[4].color, 0x40000040U);
    EXPECT_EQ(state.vertices[5].color, 0x00000000U);
    state.closeCanvas();
    state.resetFrame();
}

// The bounds of a path are those of its lines at a tolerance that nobody sees, for each command, for outlines that go on after a close and for arcs that pass the axes of their circle in both directions.
TEST(PathDraw2DTest, MeasuresTheBoundsOfEveryCommand) {
    constexpr float kFine = 0.0005F;
    std::vector<Path2D> paths(7);
    paths[0].moveTo({5.0F, -3.0F});
    paths[0].quadraticTo({60.0F, 90.0F}, {-10.0F, 20.0F});
    paths[1].moveTo({0.0F, 0.0F});
    paths[1].cubicTo({120.0F, -80.0F}, {-90.0F, 60.0F}, {30.0F, 10.0F});
    paths[2].arc({10.0F, 20.0F}, 30.0F, 0.4F, 2.0F);
    paths[3].moveTo({200.0F, 0.0F});
    paths[3].arc({10.0F, 20.0F}, 30.0F, 0.4F, -5.0F);
    paths[4].arc({10.0F, 20.0F}, 30.0F, -9.0F, 15.0F);
    paths[5].moveTo({1.0F, 2.0F});
    paths[5].lineTo({50.0F, 2.0F});
    paths[5].lineTo({50.0F, 40.0F});
    paths[5].close();
    paths[5].quadraticTo({-40.0F, 10.0F}, {1.0F, 30.0F});
    paths[6].moveTo({0.0F, 0.0F});
    paths[6].cubicTo({10.0F, 10.0F}, {20.0F, 20.0F}, {30.0F, 30.0F});
    paths[6].moveTo({900.0F, 900.0F});
    for (std::size_t index = 0; index < paths.size(); ++index) {
        Path2D::Outlines lines;
        paths[index].flatten(kFine, lines);
        const haylen::math::Rect2D expected = haylen::math::Geometry2D::bounds(lines.points);
        const haylen::math::Rect2D measured = paths[index].getBounds();
        EXPECT_NEAR(measured.getLeft(), expected.getLeft(), 0.01F) << index;
        EXPECT_NEAR(measured.getTop(), expected.getTop(), 0.01F) << index;
        EXPECT_NEAR(measured.getRight(), expected.getRight(), 0.01F) << index;
        EXPECT_NEAR(measured.getBottom(), expected.getBottom(), 0.01F) << index;
    }

    EXPECT_EQ(Path2D().getBounds(), haylen::math::Rect2D{});
}

// A path filled and stroked every frame, also at two scales, by both rules and with two strokes, and one whose commands are given again every frame, draw without allocating once their storage has grown.
TEST(PathDraw2DTest, DrawsPathsEveryFrameWithoutAllocating) {
    test::EngineFixture fixture;
    Path2D kept;
    kept.moveTo({0.0F, 0.0F});
    kept.cubicTo({60.0F, -40.0F}, {120.0F, 80.0F}, {160.0F, 0.0F});
    kept.arc({80.0F, 40.0F}, 30.0F, 0.0F, -haylen::math::Math::kTau);
    kept.close();
    Path2D rebuilt;
    const std::array<float, 2> dashes{6.0F, 3.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&kept, &rebuilt, &dashes](haylen::core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        renderer.fillPath(kept, {.color = haylen::math::Color{0.2F, 0.6F, 1.0F, 1.0F}, .rule = haylen::math::Polygon2D::FillRule::EvenOdd});
        renderer.strokePath(kept, {.width = 3.0F, .join = Stroke2D::Join::Round, .dashes = dashes}, {.transform = haylen::math::Transform2D::compose({200.0F, 100.0F}, 0.3F, {1.5F, 1.5F})});
        renderer.fillPath(kept, {.rule = haylen::math::Polygon2D::FillRule::NonZero}, {.transform = haylen::math::Transform2D::compose({300.0F, 100.0F}, 0.0F, {0.25F, 0.25F})});
        renderer.strokePath(kept, {.width = 1.0F});
        rebuilt.clear();
        rebuilt.moveTo({10.0F, 10.0F});
        rebuilt.quadraticTo({40.0F, 60.0F}, {80.0F, 10.0F});
        rebuilt.close();
        renderer.fillPath(rebuilt);
    }));
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().drawCalls, 1U);
    const test::AllocationTracker tracker;
    fixture.frames(3);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A wave and a circle beside it whose shapes change every frame fill and stroke without allocating once a cycle of their shapes has grown every storage, since outlines that neither cross nor touch fill as they are. The cycle of 60 frames repeats the same shapes in each build that the path keeps and in each frame in flight.
TEST(PathDraw2DTest, DrawsAPathThatChangesEveryFrameWithoutAllocating) {
    test::EngineFixture fixture;
    Path2D wave;
    int frame = 0;
    const std::array<float, 2> dashes{8.0F, 4.0F};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&wave, &frame, &dashes](haylen::core::Engine& engine) {
        const float phase = static_cast<float>(frame % 60) * haylen::math::Math::kTau / 60.0F;
        wave.clear();
        wave.moveTo({10.0F, 100.0F});
        for (int step = 0; step < 8; ++step) {
            const float x = 10.0F + static_cast<float>(step) * 40.0F;
            wave.quadraticTo({x + 20.0F, 100.0F + std::sin(phase + static_cast<float>(step)) * 60.0F}, {x + 40.0F, 100.0F});
        }

        wave.lineTo({330.0F, 200.0F});
        wave.lineTo({10.0F, 200.0F});
        wave.close();
        wave.arc({420.0F, 150.0F}, 30.0F + std::cos(phase) * 10.0F, 0.0F, haylen::math::Math::kTau);
        wave.close();
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        renderer.fillPath(wave, {.color = haylen::math::Color{0.2F, 0.7F, 0.5F, 1.0F}, .rule = haylen::math::Polygon2D::FillRule::EvenOdd});
        renderer.strokePath(wave, {.width = 4.0F, .join = Stroke2D::Join::Round, .dashes = dashes});
        ++frame;
    }));
    // clang-format on
    fixture.frames(60);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    const test::AllocationTracker tracker;
    fixture.frames(60);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A fill whose outlines touch, cross or lie inside each other resolves them by its rule, while outlines apart from each other fill as they are with the same edges.
TEST_F(PathCoverage2DTest, FillsSimpleOutlinesAsTheyAreAndResolvesTheOthers) {
    Path2D apart;
    apart.moveTo({0.0F, 0.0F});
    apart.lineTo({20.0F, 0.0F});
    apart.lineTo({20.0F, 20.0F});
    apart.lineTo({0.0F, 20.0F});
    apart.close();
    apart.moveTo({40.0F, 0.0F});
    apart.lineTo({40.0F, 20.0F});
    apart.lineTo({60.0F, 20.0F});
    apart.lineTo({60.0F, 0.0F});
    apart.close();
    const PathTessellation2D::Triangles& both = apart.getTessellation().getFill(apart, haylen::math::Polygon2D::FillRule::EvenOdd, 1.0F, polygons);
    EXPECT_FLOAT_EQ(coverage(both, {10.0F, 10.0F}), 255.0F);
    EXPECT_FLOAT_EQ(coverage(both, {50.0F, 10.0F}), 255.0F) << "An outline wound the other way fills too.";
    EXPECT_NEAR(coverage(both, {50.0F, 0.0F}), 127.5F, 1.0F);
    EXPECT_FLOAT_EQ(coverage(both, {30.0F, 10.0F}), 0.0F);

    // An outline that crosses itself into two triangles, and a square with a spike that runs out along one of its edges and back.
    Path2D bow;
    bow.moveTo({0.0F, 0.0F});
    bow.lineTo({40.0F, 40.0F});
    bow.lineTo({40.0F, 0.0F});
    bow.lineTo({0.0F, 40.0F});
    bow.close();
    const PathTessellation2D::Triangles& crossed = bow.getTessellation().getFill(bow, haylen::math::Polygon2D::FillRule::NonZero, 1.0F, polygons);
    EXPECT_FLOAT_EQ(coverage(crossed, {5.0F, 20.0F}), 255.0F);
    EXPECT_FLOAT_EQ(coverage(crossed, {35.0F, 20.0F}), 255.0F);
    EXPECT_FLOAT_EQ(coverage(crossed, {20.0F, 5.0F}), 0.0F);

    Path2D spike;
    spike.moveTo({0.0F, 0.0F});
    spike.lineTo({20.0F, 0.0F});
    spike.lineTo({40.0F, 0.0F});
    spike.lineTo({20.0F, 0.0F});
    spike.lineTo({20.0F, 20.0F});
    spike.lineTo({0.0F, 20.0F});
    spike.close();
    const PathTessellation2D::Triangles& folded = spike.getTessellation().getFill(spike, haylen::math::Polygon2D::FillRule::NonZero, 1.0F, polygons);
    EXPECT_FLOAT_EQ(coverage(folded, {10.0F, 10.0F}), 255.0F);
    EXPECT_FLOAT_EQ(coverage(folded, {30.0F, 1.0F}), 0.0F) << "The spike has no area to fill.";
}

} // namespace haylen::graphics2d
