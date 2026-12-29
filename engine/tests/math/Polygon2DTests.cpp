#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/MarchingSquares.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Spline2D.hpp"

namespace haylen::math {

class Polygon2DTest : public ::testing::Test {
  protected:
    static Polygon2D::Outline square(float x, float y, float size) {
        return {{x, y}, {x + size, y}, {x + size, y + size}, {x, y + size}};
    }

    static Polygon2D::Outline circle(Vec2 center, float radius, int segments) {
        Polygon2D::Outline outline;
        for (int index = 0; index < segments; ++index) {
            outline.push_back(center + Vec2::fromAngle(Math::kTau * static_cast<float>(index) / static_cast<float>(segments), radius));
        }

        return outline;
    }

    static float area(const std::vector<Polygon2D::Outline>& shape) {
        float total = 0.0F;
        for (const Polygon2D::Outline& outline : shape) {
            total += Geometry2D::signedArea(outline);
        }

        return total;
    }
};

TEST_F(Polygon2DTest, BooleanAreasFollowInclusionExclusion) {
    const std::vector<Polygon2D::Outline> first{square(0.0F, 0.0F, 10.0F)};
    const std::vector<Polygon2D::Outline> second{square(5.0F, 5.0F, 10.0F)};

    EXPECT_NEAR(area(Polygon2D::unite(first, second)), 175.0F, 1e-3F);
    EXPECT_NEAR(area(Polygon2D::intersect(first, second)), 25.0F, 1e-3F);
    EXPECT_NEAR(area(Polygon2D::subtract(first, second)), 75.0F, 1e-3F);
    EXPECT_NEAR(area(Polygon2D::exclude(first, second)), 150.0F, 1e-3F);
    EXPECT_NEAR(Polygon2D::getArea(first), 100.0F, 1e-3F);
}

TEST_F(Polygon2DTest, ResultsWindOuterOutlinesPositiveAndHolesNegative) {
    const std::vector<Polygon2D::Outline> outer{square(0.0F, 0.0F, 30.0F)};
    const std::vector<Polygon2D::Outline> inner{square(10.0F, 10.0F, 10.0F)};

    const std::vector<Polygon2D::Outline> ring = Polygon2D::subtract(outer, inner);
    ASSERT_EQ(ring.size(), 2U);
    EXPECT_EQ(std::count_if(ring.begin(), ring.end(), [](const Polygon2D::Outline& outline) { return Geometry2D::signedArea(outline) > 0.0F; }), 1);
    EXPECT_NEAR(area(ring), 800.0F, 1e-3F);

    // A clockwise input fills the same area as a counter-clockwise one.
    Polygon2D::Outline reversed = square(0.0F, 0.0F, 10.0F);
    std::reverse(reversed.begin(), reversed.end());
    EXPECT_NEAR(Polygon2D::getArea(std::vector<Polygon2D::Outline>{reversed}), 100.0F, 1e-3F);
}

// Shapes that touch at their corners leave holes that hang on the outline by a point, and the union keeps each one. The points of the test lie away from every side.
TEST_F(Polygon2DTest, UnitesTouchingShapesWithoutLosingAHole) {
    constexpr int kSide = 8;
    constexpr std::array<Vec2, 4> kPoints{{{0.2F, 0.35F}, {0.7F, 0.15F}, {0.35F, 0.8F}, {0.85F, 0.65F}}};
    for (int seed = 0; seed < 300; ++seed) {
        Random random(static_cast<std::uint64_t>(seed) + 1);
        const float lean = std::array{0.03F, 0.05F, 0.06F}[static_cast<std::size_t>(seed) % 3];
        const std::array<Polygon2D::Outline, 5> shapes{{
            {{0.0F, 0.0F}, {1.0F, 0.0F}, {1.0F, 1.0F}, {0.0F, 1.0F}},
            {{0.0F, 1.0F}, {1.0F + lean, -lean}, {1.0F, 1.0F}},
            {{-lean, 0.0F}, {1.0F, 0.0F}, {1.0F, 1.0F}, {0.0F, 1.0F}},
            {{0.0F, 0.0F}, {1.0F, 0.0F}, {1.0F, 1.0F}, {lean, 1.0F}},
            {{0.0F, 0.0F}, {1.0F, 1.0F}, {0.0F, 1.0F}},
        }};
        std::vector<Polygon2D::Outline> ground;
        for (int cell = 0; cell < kSide * kSide; ++cell) {
            const int kind = random.range(0, 7);
            if (kind == 7) {
                continue;
            }

            Polygon2D::Outline& outline = ground.emplace_back(shapes[kind > 4 ? 0 : static_cast<std::size_t>(kind)]);
            for (Vec2& point : outline) {
                point = (point + Vec2{static_cast<float>(cell % kSide), static_cast<float>(cell / kSide)}) * 32.0F;
            }
        }

        const std::vector<Polygon2D::Outline> whole = Polygon2D::unite(ground);
        int wrong = 0;
        for (int cell = 0; cell < kSide * kSide; ++cell) {
            for (const Vec2 place : kPoints) {
                const Vec2 point = (place + Vec2{static_cast<float>(cell % kSide), static_cast<float>(cell / kSide)}) * 32.0F;
                // clang-format off
                const auto holds = [point](const Polygon2D::Outline& outline) { return Geometry2D::contains(outline, point); };
                // clang-format on
                const bool filled = std::ranges::count_if(whole, holds) % 2 != 0;
                wrong += filled != std::ranges::any_of(ground, holds) ? 1 : 0;
            }
        }

        EXPECT_EQ(wrong, 0) << seed;
    }
}

TEST_F(Polygon2DTest, OffsetGrowsAndShrinks) {
    const std::vector<Polygon2D::Outline> shape{square(0.0F, 0.0F, 10.0F)};

    EXPECT_NEAR(area(Polygon2D::offset(shape, 1.0F, {.join = Polygon2D::Join::Miter})), 144.0F, 1e-2F);
    EXPECT_NEAR(area(Polygon2D::offset(shape, -1.0F, {.join = Polygon2D::Join::Miter})), 64.0F, 1e-2F);
    // Round corners add a quarter circle at each corner instead of a square.
    EXPECT_NEAR(area(Polygon2D::offset(shape, 1.0F)), 140.0F + Math::kPi, 0.05F);
    EXPECT_TRUE(Polygon2D::offset(shape, -6.0F).empty());

    // A bevel cuts each corner straight between the grown sides, and a square join cuts it at the offset distance from the corner.
    EXPECT_NEAR(area(Polygon2D::offset(shape, 1.0F, {.join = Polygon2D::Join::Bevel})), 142.0F, 1e-2F);
    EXPECT_NEAR(area(Polygon2D::offset(shape, 1.0F, {.join = Polygon2D::Join::Square})), 132.0F + 8.0F * std::numbers::sqrt2_v<float>, 0.05F);
}

TEST_F(Polygon2DTest, StrokesLinesWithTheirCapsAndJoins) {
    const std::vector<Polygon2D::Outline> line{{{0.0F, 0.0F}, {10.0F, 0.0F}}};
    EXPECT_NEAR(area(Polygon2D::stroke(line, {.width = 2.0F})), 20.0F, 1e-2F);
    EXPECT_NEAR(area(Polygon2D::stroke(line, {.width = 2.0F, .cap = Polygon2D::Cap::Square})), 24.0F, 1e-2F);
    EXPECT_NEAR(area(Polygon2D::stroke(line, {.width = 2.0F, .cap = Polygon2D::Cap::Round})), 20.0F + Math::kPi, 0.05F);

    // A line of one point shows its caps alone.
    const std::vector<Polygon2D::Outline> dot{{{5.0F, 5.0F}, {5.0F, 5.0F}}};
    EXPECT_TRUE(Polygon2D::stroke(dot, {.width = 2.0F}).empty());
    EXPECT_NEAR(area(Polygon2D::stroke(dot, {.width = 2.0F, .cap = Polygon2D::Cap::Square})), 4.0F, 1e-2F);
    EXPECT_NEAR(area(Polygon2D::stroke(dot, {.width = 2.0F, .cap = Polygon2D::Cap::Round})), Math::kPi, 0.05F);

    // A closed line covers a frame around its outline, whose middle stays open.
    const std::vector<Polygon2D::Outline> frame = Polygon2D::stroke(std::vector<Polygon2D::Outline>{square(0.0F, 0.0F, 10.0F)}, {.width = 2.0F, .closed = true});
    EXPECT_EQ(frame.size(), 2U);
    EXPECT_NEAR(area(frame), 80.0F, 1e-2F);
    EXPECT_THROW(static_cast<void>(Polygon2D::stroke(line, {.width = 0.0F})), std::invalid_argument);
}

TEST_F(Polygon2DTest, ResolvesNestedOutlinesByTheirRule) {
    const std::vector<Polygon2D::Outline> nested{square(0.0F, 0.0F, 10.0F), square(2.0F, 2.0F, 6.0F)};
    EXPECT_NEAR(area(Polygon2D::resolve(nested, Polygon2D::FillRule::NonZero)), 100.0F, 1e-2F);
    EXPECT_NEAR(area(Polygon2D::resolve(nested, Polygon2D::FillRule::EvenOdd)), 64.0F, 1e-2F);
}

TEST_F(Polygon2DTest, SimplifyDropsPointsWithinTheTolerance) {
    const std::vector<Vec2> line{{0.0F, 0.0F}, {1.0F, 0.05F}, {2.0F, -0.05F}, {3.0F, 0.0F}, {3.0F, 3.0F}};
    const Polygon2D::Outline simplified = Polygon2D::simplify(line, 0.1F, false);
    EXPECT_EQ(simplified, (Polygon2D::Outline{{0.0F, 0.0F}, {3.0F, 0.0F}, {3.0F, 3.0F}}));
    EXPECT_EQ(Polygon2D::simplify(line, 0.01F, false).size(), line.size());

    Polygon2D::Outline dense;
    for (int index = 0; index < 40; ++index) {
        dense.push_back({static_cast<float>(index), 0.0F});
    }

    for (int index = 0; index < 40; ++index) {
        dense.push_back({40.0F, static_cast<float>(index)});
    }

    dense.push_back({0.0F, 40.0F});
    const Polygon2D::Outline corners = Polygon2D::simplify(dense, 0.5F);
    EXPECT_EQ(corners.size(), 4U);
    EXPECT_NEAR(std::fabs(Geometry2D::signedArea(corners)), 1580.0F, 1e-3F);

    // An outline thinner than the tolerance still keeps three points, even when all its points are the same.
    EXPECT_EQ(Polygon2D::simplify(std::vector<Vec2>{{0.0F, 0.0F}, {10.0F, 0.1F}, {20.0F, 0.0F}, {10.0F, -0.1F}}, 1.0F).size(), 3U);
    EXPECT_EQ(Polygon2D::simplify(std::vector<Vec2>{{5.0F, 5.0F}, {5.0F, 5.0F}, {5.0F, 5.0F}, {5.0F, 5.0F}}, 1.0F).size(), 3U);
}

TEST_F(Polygon2DTest, DecompositionCoversTheShapeWithConvexPieces) {
    // An L shape with a notch and a hole.
    const Polygon2D::Outline outline{{0.0F, 0.0F}, {60.0F, 0.0F}, {60.0F, 20.0F}, {30.0F, 25.0F}, {20.0F, 60.0F}, {0.0F, 60.0F}};
    Polygon2D::Outline hole = square(5.0F, 5.0F, 8.0F);
    std::reverse(hole.begin(), hole.end());
    const std::vector<Polygon2D::Outline> shape{outline, hole};

    const std::vector<Polygon2D::Outline> pieces = Polygon2D::decompose(shape);
    ASSERT_FALSE(pieces.empty());
    float total = 0.0F;
    for (const Polygon2D::Outline& piece : pieces) {
        EXPECT_TRUE(Geometry2D::isConvex(piece));
        EXPECT_LE(piece.size(), 8U);
        EXPECT_GT(Geometry2D::signedArea(piece), 0.0F);
        total += Geometry2D::signedArea(piece);
    }

    EXPECT_NEAR(total, Polygon2D::getArea(shape), 0.05F);
    EXPECT_NEAR(area(Polygon2D::unite(pieces)), Polygon2D::getArea(shape), 0.05F);
    EXPECT_LT(pieces.size(), Polygon2D::decompose(shape, 3).size());

    EXPECT_EQ(Polygon2D::decompose(std::vector<Polygon2D::Outline>{square(0.0F, 0.0F, 4.0F)}).size(), 1U);
    EXPECT_THROW(static_cast<void>(Polygon2D::decompose(shape, 2)), std::invalid_argument);
}

TEST(MarchingSquaresTest, TracesClosedOutlinesAroundAField) {
    // A 3 by 3 block of ones in a 7 by 7 field.
    std::vector<float> field(49, 0.0F);
    for (int y = 2; y <= 4; ++y) {
        for (int x = 2; x <= 4; ++x) {
            field[static_cast<std::size_t>(y * 7 + x)] = 1.0F;
        }
    }

    const std::vector<std::vector<Vec2>> outlines = MarchingSquares::trace(field, 7, 7, {.threshold = 0.5F, .spacing = 2.0F, .origin = {10.0F, 0.0F}});
    ASSERT_EQ(outlines.size(), 1U);
    EXPECT_GT(Geometry2D::signedArea(outlines[0]), 0.0F);
    // The outline runs halfway between inside and outside samples, cutting the corners diagonally.
    EXPECT_NEAR(Geometry2D::signedArea(outlines[0]), (9.0F - 0.5F) * 4.0F, 1e-3F);
    const Rect2D bounds = Geometry2D::bounds(outlines[0]);
    EXPECT_FLOAT_EQ(bounds.x, 13.0F);
    EXPECT_FLOAT_EQ(bounds.width, 6.0F);

    EXPECT_THROW(static_cast<void>(MarchingSquares::trace(field, 6, 7)), std::invalid_argument);

    // An empty grid traces nothing, however long its other side is.
    EXPECT_TRUE(MarchingSquares::trace({}, 0, 100000000).empty());
    EXPECT_TRUE(MarchingSquares::traceBitmap({}, 100000000, 0).empty());
}

TEST(MarchingSquaresTest, TracesHolesAndSeparateIslandsOfABitmap) {
    // A ring with a hole in the middle and a separate pixel.
    const std::vector<std::uint8_t> pixels{
        1, 1, 1, 0, 0, //
        1, 0, 1, 0, 1, //
        1, 1, 1, 0, 0, //
    };
    const std::vector<std::vector<Vec2>> outlines = MarchingSquares::traceBitmap(pixels, 5, 3);
    ASSERT_EQ(outlines.size(), 3U);

    int holes = 0;
    float total = 0.0F;
    for (const std::vector<Vec2>& outline : outlines) {
        holes += Geometry2D::signedArea(outline) < 0.0F ? 1 : 0;
        total += Geometry2D::signedArea(outline);
        // Consecutive points never repeat, and the last point does not repeat the first.
        for (std::size_t index = 0; index < outline.size(); ++index) {
            EXPECT_NE(outline[index], outline[(index + 1) % outline.size()]);
        }
    }

    EXPECT_EQ(holes, 1);
    // Outlines cut an eighth of a pixel from every outer corner, so the ring covers 9 - 0.5 around a hole of 0.5, and the lone pixel covers 0.5.
    EXPECT_NEAR(total, 8.5F, 1e-4F);
    EXPECT_THROW(static_cast<void>(MarchingSquares::traceBitmap(pixels, 4, 3)), std::invalid_argument);
}

// A cell with only two diagonal corners inside joins them when the average of its four samples is inside, and keeps them apart otherwise.
TEST(MarchingSquaresTest, JoinsDiagonalCornersWhoseCenterIsInside) {
    EXPECT_EQ(MarchingSquares::trace(std::vector<float>{1.0F, 0.2F, 0.2F, 1.0F}, 2, 2).size(), 1U);
    EXPECT_EQ(MarchingSquares::trace(std::vector<float>{0.2F, 1.0F, 1.0F, 0.2F}, 2, 2).size(), 1U);
    EXPECT_EQ(MarchingSquares::trace(std::vector<float>{0.6F, 0.0F, 0.0F, 0.6F}, 2, 2).size(), 2U);
    EXPECT_EQ(MarchingSquares::trace(std::vector<float>{0.0F, 0.6F, 0.6F, 0.0F}, 2, 2).size(), 2U);
}

TEST(MarchingSquaresTest, ClosesAreasAlongTheEdgeOfTheGrid) {
    const std::vector<float> full(16, 1.0F);
    const std::vector<std::vector<Vec2>> outlines = MarchingSquares::trace(full, 4, 4);
    ASSERT_EQ(outlines.size(), 1U);
    EXPECT_NEAR(Geometry2D::signedArea(outlines[0]), 9.0F, 1e-4F);
    EXPECT_TRUE(MarchingSquares::trace(std::vector<float>(16, 0.0F), 4, 4).empty());
}

TEST(SplineTest, CatmullRomPassesThroughItsPoints) {
    const Spline2D spline({{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}});
    EXPECT_EQ(spline.getSegmentCount(), 3U);
    EXPECT_EQ(spline.getPoint(0.0F), Vec2(0.0F, 0.0F));
    EXPECT_NEAR(spline.getPoint(1.0F / 3.0F).x, 100.0F, 1e-3F);
    EXPECT_NEAR(spline.getPoint(1.0F).y, 100.0F, 1e-3F);
    EXPECT_GT(spline.getLength(), 300.0F);

    const Spline2D loop({{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}}, {.closed = true});
    EXPECT_EQ(loop.getSegmentCount(), 4U);
    EXPECT_NEAR(Vec2::distance(loop.getPoint(1.0F), loop.getPoint(0.0F)), 0.0F, 1e-3F);
}

TEST(SplineTest, AParameterThatIsNotANumberGivesAPointThatIsNotANumber) {
    const Spline2D spline({{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}});
    EXPECT_TRUE(std::isnan(spline.getPoint(std::numeric_limits<float>::quiet_NaN()).x));
}

TEST(SplineTest, SamplesEvenlyByDistance) {
    const Spline2D curve({{0.0F, 0.0F}, {50.0F, 80.0F}, {150.0F, -40.0F}, {200.0F, 30.0F}}, {.kind = Spline2D::Kind::Bezier});
    const std::vector<Vec2> points = curve.sampleByDistance(10.0F);
    ASSERT_GT(points.size(), 10U);

    for (std::size_t index = 1; index + 1 < points.size(); ++index) {
        EXPECT_NEAR(Vec2::distance(points[index - 1], points[index]), 10.0F, 0.2F);
    }

    EXPECT_EQ(points.back(), curve.getPoint(1.0F));
    EXPECT_EQ(curve.getPoint(0.0F), Vec2(0.0F, 0.0F));
    EXPECT_NEAR(curve.getPoint(1.0F).x, 200.0F, 1e-3F);

    const Vec2 middle = curve.getPointAtDistance(curve.getLength() * 0.5F);
    EXPECT_EQ(middle, curve.getPoint(curve.getParameterAtDistance(curve.getLength() * 0.5F)));
    EXPECT_NEAR(curve.getTangentAtDistance(0.0F).getLength(), 1.0F, 1e-4F);
    EXPECT_EQ(curve.getParameterAtDistance(curve.getLength() + 50.0F), 1.0F);
    EXPECT_EQ(curve.getDistanceAtParameter(1.5F), curve.getLength());
}

TEST(SplineTest, ATangentHoldsAfterManyLapsAndOnACurveOfManyPoints) {
    const Spline2D loop({{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}}, {.closed = true});
    EXPECT_NEAR(Vec2::distance(loop.getTangent(10000.375F), loop.getTangent(0.375F)), 0.0F, 1e-3F);

    std::vector<Vec2> track;
    for (int index = 0; index < 50000; ++index) {
        track.push_back({static_cast<float>(index), 0.0F});
    }

    EXPECT_EQ(Spline2D(std::move(track)).getTangent(0.8F), Vec2(1.0F, 0.0F));
}

TEST(SplineTest, CurvesWithoutLengthStayAtTheirStart) {
    const Spline2D dot({{0.0F, 0.0F}, {0.0F, 0.0F}});
    EXPECT_EQ(dot.getLength(), 0.0F);
    EXPECT_EQ(dot.getParameterAtDistance(10.0F), 0.0F);
    EXPECT_EQ(dot.getDistanceAtParameter(0.7F), 0.0F);
    EXPECT_EQ(dot.sampleByDistance(1.0F), std::vector<Vec2>{Vec2{}});
}

// Flattening keeps every part of the curve within the tolerance of the lines between its points, spends points where the curve bends, and leaves a straight curve with the few points every segment splits into.
TEST(SplineTest, FlattensWithinTheTolerance) {
    const Spline2D curve({{0.0F, 0.0F}, {50.0F, 120.0F}, {150.0F, -80.0F}, {200.0F, 30.0F}}, {.kind = Spline2D::Kind::Bezier});
    std::vector<Vec2> fine;
    curve.flatten(0.25F, fine);
    EXPECT_EQ(fine.front(), curve.getPoint(0.0F));
    EXPECT_EQ(fine.back(), curve.getPoint(1.0F));

    for (const Vec2 point : curve.sample(2000)) {
        float nearest = std::numeric_limits<float>::max();
        for (std::size_t index = 1; index < fine.size(); ++index) {
            nearest = std::min(nearest, Geometry2D::distanceToSegment({fine[index - 1], fine[index]}, point));
        }

        EXPECT_LE(nearest, 0.3F);
    }

    std::vector<Vec2> coarse;
    curve.flatten(4.0F, coarse);
    EXPECT_LT(coarse.size(), fine.size());

    std::vector<Vec2> straight;
    Spline2D({{0.0F, 0.0F}, {10.0F, 0.0F}, {20.0F, 0.0F}, {30.0F, 0.0F}}, {.kind = Spline2D::Kind::Bezier}).flatten(0.01F, straight);
    EXPECT_EQ(straight.size(), 5U);

    // A closed curve ends one step short of its start, which the stroke joins back.
    std::vector<Vec2> loop;
    Spline2D({{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}}, {.closed = true}).flatten(0.5F, loop);
    EXPECT_GT(Vec2::distance(loop.back(), loop.front()), 0.0F);
    EXPECT_THROW(curve.flatten(0.0F, loop), std::invalid_argument);
}

// A closed Bezier curve takes 3n points and its last segment ends on the first point.
TEST(SplineTest, ClosedBezierCurvesReturnToTheirFirstPoint) {
    const Spline2D loop({{0.0F, 0.0F}, {10.0F, 0.0F}, {10.0F, 10.0F}}, {.kind = Spline2D::Kind::Bezier, .closed = true});
    EXPECT_EQ(loop.getSegmentCount(), 1U);
    EXPECT_EQ(loop.getPoint(0.5F), Vec2(7.5F, 3.75F));
    EXPECT_THROW(Spline2D({{0.0F, 0.0F}, {1.0F, 0.0F}, {2.0F, 0.0F}, {3.0F, 0.0F}}, {.kind = Spline2D::Kind::Bezier, .closed = true}), std::invalid_argument);
}

TEST(SplineTest, ClosedCurvesKeepWrappedDistancesOnTheCurve) {
    const Spline2D loop({{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}}, {.closed = true});

    // The tiniest negative distance wraps to a remainder that rounds just below zero.
    const float parameter = loop.getParameterAtDistance(-std::numeric_limits<float>::denorm_min());
    EXPECT_GE(parameter, 0.0F);
    EXPECT_LE(parameter, 1.0F);
}

TEST(SplineTest, BSplineReachesItsEndsAndSmoothsBetween) {
    const Spline2D spline({{0.0F, 0.0F}, {10.0F, 10.0F}, {20.0F, 0.0F}}, {.kind = Spline2D::Kind::BSpline});
    EXPECT_EQ(spline.getSegmentCount(), 4U);
    EXPECT_NEAR(Vec2::distance(spline.getPoint(0.0F), {0.0F, 0.0F}), 0.0F, 1e-4F);
    EXPECT_NEAR(Vec2::distance(spline.getPoint(1.0F), {20.0F, 0.0F}), 0.0F, 1e-4F);
    // The curve stays below the middle control point instead of passing through it.
    EXPECT_LT(spline.getPoint(0.5F).y, 10.0F);
    EXPECT_EQ(spline.sample(5).size(), 5U);
}

TEST(SplineTest, RejectsWrongPointCounts) {
    EXPECT_THROW(Spline2D({{0.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(Spline2D({{0.0F, 0.0F}, {1.0F, 0.0F}, {2.0F, 0.0F}}, {.kind = Spline2D::Kind::Bezier}), std::invalid_argument);
    EXPECT_THROW(Spline2D({{0.0F, 0.0F}, {1.0F, 0.0F}}, {.kind = Spline2D::Kind::BSpline, .closed = true}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Spline2D({{0.0F, 0.0F}, {1.0F, 0.0F}}).sampleByDistance(0.0F)), std::invalid_argument);
}

TEST(SplineTest, RefusesToSampleMorePointsThanItsBound) {
    const Spline2D line({{0.0F, 0.0F}, {1.0F, 0.0F}});
    EXPECT_THROW(static_cast<void>(line.sample(16777217)), std::invalid_argument);
}

} // namespace haylen::math
