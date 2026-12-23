#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <vector>

#include "haylen/math/CurveFrame3D.hpp"
#include "haylen/math/CurvePath3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/NurbsSurface.hpp"
#include "haylen/math/NurbsVolume.hpp"
#include "haylen/math/Spline2D.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::math {

class Spline3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1e-3F;

    static std::vector<Vec3> lift(const std::vector<Vec2>& points) {
        std::vector<Vec3> lifted;
        for (const Vec2 point : points) {
            lifted.push_back({point.x, point.y, 0.0F});
        }

        return lifted;
    }

    // Compares the curve with the 2D spline of the same points in the plane where z is zero, which evaluates every kind its own way.
    static void expectSameAsFlat(const std::vector<Vec2>& points, Spline2D::Kind flatKind, Spline3D::Kind kind, bool closed) {
        const Spline2D flat(points, flatKind, closed);
        const Spline3D curve(lift(points), {.kind = kind, .closed = closed});
        EXPECT_EQ(curve.getSegmentCount(), flat.getSegmentCount());
        for (int step = 0; step <= 100; ++step) {
            const float t = static_cast<float>(step) / 100.0F;
            const Vec2 expected = flat.getPoint(t);
            const Vec3 actual = curve.getPoint(t);
            EXPECT_NEAR(actual.x, expected.x, 1e-3F) << t;
            EXPECT_NEAR(actual.y, expected.y, 1e-3F) << t;
            EXPECT_EQ(actual.z, 0.0F);
        }

        EXPECT_NEAR(curve.getLength(), flat.getLength(), flat.getLength() * 1e-4F);
    }

    static void expectNear(Vec3 actual, Vec3 expected, float tolerance) {
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
    }

    // The quarter of the unit circle in the plane of x and y, the conic that a rational curve of degree 2 draws exactly.
    static Spline3D quarterCircle() {
        return Spline3D({{1.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, {.kind = Spline3D::Kind::Nurbs, .weights = {1.0F, std::sqrt(0.5F), 1.0F}, .knots = {0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 1.0F}, .degree = 2});
    }
};

TEST_F(Spline3DTest, MatchesTheFlatSplineOfEveryKind) {
    const std::vector<Vec2> points{{0.0F, 0.0F}, {40.0F, 80.0F}, {120.0F, -20.0F}, {160.0F, 40.0F}, {200.0F, 10.0F}, {260.0F, 90.0F}, {300.0F, 0.0F}};
    expectSameAsFlat(points, Spline2D::Kind::CatmullRom, Spline3D::Kind::CatmullRom, false);
    expectSameAsFlat(points, Spline2D::Kind::CatmullRom, Spline3D::Kind::CatmullRom, true);
    expectSameAsFlat(points, Spline2D::Kind::Bezier, Spline3D::Kind::Bezier, false);
    expectSameAsFlat({{900.0F, 400.0F}, {900.0F, 400.0F}, {1700.0F, 300.0F}, {1700.0F, 300.0F}}, Spline2D::Kind::CatmullRom, Spline3D::Kind::CatmullRom, false);
    expectSameAsFlat({points.begin(), points.begin() + 6}, Spline2D::Kind::Bezier, Spline3D::Kind::Bezier, true);
    expectSameAsFlat(points, Spline2D::Kind::BSpline, Spline3D::Kind::BSpline, false);
    expectSameAsFlat(points, Spline2D::Kind::BSpline, Spline3D::Kind::BSpline, true);
}

// A Catmull-Rom curve passes through its points, and the curve and its direction meet without a jump at every point where two segments join, where a B-spline keeps its velocity too.
TEST_F(Spline3DTest, PassesThroughItsPointsAndJoinsSmoothly) {
    const std::vector<Vec3> points{{0.0F, 0.0F, 0.0F}, {2.0F, 3.0F, -1.0F}, {5.0F, 1.0F, 2.0F}, {7.0F, 4.0F, 0.0F}, {9.0F, 0.0F, 3.0F}};
    for (const Spline3D::Kind kind : {Spline3D::Kind::CatmullRom, Spline3D::Kind::BSpline}) {
        const Spline3D curve(points, {.kind = kind});
        const auto segments = static_cast<float>(curve.getSegmentCount());
        for (std::size_t join = 1; join < curve.getSegmentCount(); ++join) {
            const float t = static_cast<float>(join) / segments;
            const Spline3D::Derivatives before = curve.getDerivatives(t - 1e-4F);
            const Spline3D::Derivatives after = curve.getDerivatives(t + 1e-4F);
            expectNear(before.point, after.point, 1e-2F);
            EXPECT_GT(Vec3::dot(before.first.getNormalized(), after.first.getNormalized()), 0.999F) << join;
            if (kind == Spline3D::Kind::BSpline) {
                expectNear(before.first, after.first, before.first.getLength() * 1e-2F);
            }

            if (kind == Spline3D::Kind::CatmullRom) {
                expectNear(curve.getPoint(t), points[join], 1e-4F);
            }
        }
    }

    const Spline3D open(points);
    expectNear(open.getPoint(0.0F), points.front(), 1e-6F);
    expectNear(open.getPoint(1.0F), points.back(), 1e-5F);
    const Spline3D bSpline(points, {.kind = Spline3D::Kind::BSpline});
    expectNear(bSpline.getPoint(0.0F), points.front(), 1e-6F);
    expectNear(bSpline.getPoint(1.0F), points.back(), 1e-5F);

    // A closed curve ends where it starts, in the same direction.
    const Spline3D loop(points, {.closed = true});
    expectNear(loop.getPoint(1.0F), loop.getPoint(0.0F), 1e-5F);
    EXPECT_GT(Vec3::dot(loop.getTangent(0.9999F), loop.getTangent(0.0001F)), 0.999F);
}

TEST_F(Spline3DTest, DerivativesMatchTheChangeOfThePoint) {
    const Spline3D curve({{0.0F, 0.0F, 0.0F}, {1.0F, 2.0F, 0.5F}, {3.0F, 2.5F, -1.0F}, {4.0F, 0.0F, 0.0F}, {6.0F, 1.0F, 2.0F}, {7.0F, 3.0F, 1.0F}, {9.0F, 0.0F, 0.0F}}, {.kind = Spline3D::Kind::Bezier});
    for (const float t : {0.1F, 0.3F, 0.45F, 0.7F, 0.9F}) {
        const Spline3D::Derivatives at = curve.getDerivatives(t);
        const Vec3 velocity = (curve.getPoint(t + kStep) - curve.getPoint(t - kStep)) / (2.0F * kStep);
        const Vec3 acceleration = (curve.getDerivatives(t + kStep).first - curve.getDerivatives(t - kStep).first) / (2.0F * kStep);
        expectNear(at.first, velocity, velocity.getLength() * 1e-2F);
        expectNear(at.second, acceleration, acceleration.getLength() * 2e-2F + 0.5F);
    }

    const Vec3 tangent = curve.getTangent(0.3F);
    EXPECT_NEAR(tangent.getLength(), 1.0F, 1e-5F);
    EXPECT_GT(Vec3::dot(tangent, curve.getDerivatives(0.3F).first), 0.0F);
}

// Weights pull a NURBS curve toward their points, so the right weights draw a circle that no polynomial curve can.
TEST_F(Spline3DTest, DrawsExactConicsWithWeightsAndKnots) {
    const Spline3D arc = quarterCircle();
    EXPECT_EQ(arc.getKind(), Spline3D::Kind::Nurbs);
    EXPECT_EQ(arc.getDegree(), 2);
    EXPECT_EQ(arc.getSegmentCount(), 1U);
    for (int step = 0; step <= 50; ++step) {
        EXPECT_NEAR(arc.getPoint(static_cast<float>(step) / 50.0F).getLength(), 1.0F, 1e-5F) << step;
        EXPECT_NEAR(Vec3::dot(arc.getPoint(static_cast<float>(step) / 50.0F), arc.getTangent(static_cast<float>(step) / 50.0F)), 0.0F, 1e-4F) << step;
    }

    EXPECT_NEAR(arc.getLength(), Math::kHalfPi, 1e-3F);

    // Clamped uniform knots come from the points when none are given, so the curve reaches both ends.
    const Spline3D uniform({{0.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, {3.0F, 1.0F, 0.0F}, {4.0F, 0.0F, 0.0F}}, {.kind = Spline3D::Kind::Nurbs});
    EXPECT_EQ(uniform.getKnots(), (std::vector<float>{0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 2.0F, 2.0F, 2.0F, 2.0F}));
    EXPECT_EQ(uniform.getSegmentCount(), 2U);
    expectNear(uniform.getPoint(0.0F), {0.0F, 0.0F, 0.0F}, 1e-6F);
    expectNear(uniform.getPoint(1.0F), {4.0F, 0.0F, 0.0F}, 1e-5F);

    // A straight line of degree 1 has its length exactly and walks at an even speed by distance.
    const Spline3D line({{0.0F, 0.0F, 0.0F}, {3.0F, 4.0F, 0.0F}, {3.0F, 4.0F, 12.0F}}, {.kind = Spline3D::Kind::Nurbs, .degree = 1});
    EXPECT_NEAR(line.getLength(), 17.0F, 1e-3F);
    expectNear(line.getPointAtDistance(5.0F), {3.0F, 4.0F, 0.0F}, 1e-3F);
    expectNear(line.getPointAtDistance(11.0F), {3.0F, 4.0F, 6.0F}, 1e-3F);
    expectNear(line.getTangentAtDistance(11.0F), {0.0F, 0.0F, 1.0F}, 1e-5F);
}

// Ellipses and arcs are exact NURBS curves of pieces of at most a quarter turn, so every point lies on them, and a whole turn closes the curve so its distances wrap around.
TEST_F(Spline3DTest, DrawsExactEllipsesAndArcsInSpace) {
    const Vec3 center{1.0F, 2.0F, -3.0F};
    const Vec3 xAxis{4.0F, 0.0F, 0.0F};
    const Vec3 yAxis{0.0F, 1.0F, -1.0F};
    const Spline3D orbit = Spline3D::ellipse(center, xAxis, yAxis);
    EXPECT_TRUE(orbit.isClosed());
    EXPECT_EQ(orbit.getDegree(), 2);
    EXPECT_EQ(orbit.getSegmentCount(), 4U);
    for (int step = 0; step <= 64; ++step) {
        // The point lies on the ellipse when its coordinates along the two axes, which are at right angles here, make a point of the unit circle.
        const Vec3 offset = orbit.getPoint(static_cast<float>(step) / 64.0F) - center;
        const float along = Vec3::dot(offset, xAxis) / xAxis.getLengthSquared();
        const float across = Vec3::dot(offset, yAxis) / yAxis.getLengthSquared();
        EXPECT_NEAR(along * along + across * across, 1.0F, 1e-5F) << step;
    }

    expectNear(orbit.getPoint(0.0F), center + xAxis, 1e-5F);
    expectNear(orbit.getPoint(0.25F), center + yAxis, 1e-5F);
    expectNear(orbit.getPointAtDistance(orbit.getLength() + 0.5F), orbit.getPointAtDistance(0.5F), 1e-4F);
    const std::vector<CurveFrame3D> frames = orbit.getFrames(9);
    expectNear(frames.back().normal, frames.front().normal, 1e-4F);

    // A half of an ellipse takes two pieces and keeps its ends open.
    const Spline3D half = Spline3D::ellipse(center, xAxis, yAxis, 0.0F, Math::kPi);
    EXPECT_FALSE(half.isClosed());
    EXPECT_EQ(half.getSegmentCount(), 2U);
    expectNear(half.getPoint(1.0F), center - xAxis, 1e-5F);

    // An arc turns its start around the normal by the right hand, and its length is the radius times the angle.
    const Spline3D bend = Spline3D::arc({0.0F, 0.0F, 0.0F}, {5.0F, 0.0F, 0.0F}, Vec3::up(), Math::kHalfPi);
    expectNear(bend.getPoint(1.0F), {0.0F, 0.0F, -5.0F}, 1e-5F);
    EXPECT_NEAR(bend.getLength(), 5.0F * Math::kHalfPi, 5e-3F);
    expectNear(bend.getTangent(0.0F), {0.0F, 0.0F, -1.0F}, 1e-5F);

    // A start above the center turns around the foot of the axis at its own height.
    const Spline3D raised = Spline3D::arc({0.0F, 0.0F, 0.0F}, {2.0F, 3.0F, 0.0F}, Vec3::up(), Math::kTau);
    EXPECT_TRUE(raised.isClosed());
    EXPECT_NEAR(raised.getLength(), 2.0F * Math::kTau, 5e-3F);
    expectNear(raised.getPoint(0.5F), {-2.0F, 3.0F, 0.0F}, 1e-5F);

    // An arc through three points passes through the middle one on its way and ends at the last.
    const Spline3D through = Spline3D::arcThrough({1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}, {-1.0F, 0.0F, 0.0F});
    EXPECT_NEAR(through.getClosestPoint({0.0F, 0.0F, -1.0F}).distance, 0.0F, 1e-4F);
    expectNear(through.getPoint(1.0F), {-1.0F, 0.0F, 0.0F}, 1e-5F);
    EXPECT_NEAR(through.getLength(), Math::kPi, 1e-3F);
    const Spline3D longWay = Spline3D::arcThrough({1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F});
    EXPECT_NEAR(longWay.getLength(), Math::kPi * 1.5F, 1e-3F);

    // Arcs join the other curves of a path with their exact tangents.
    const Spline3D straight({{-5.0F, 0.0F, 5.0F}, {5.0F, 0.0F, 5.0F}}, {.kind = Spline3D::Kind::Linear});
    const CurvePath3D road({straight, Spline3D::arc({5.0F, 0.0F, 0.0F}, {5.0F, 0.0F, 5.0F}, Vec3::up(), Math::kHalfPi)});
    EXPECT_EQ(road.getJoins(), (std::vector<CurvePath3D::Continuity>{CurvePath3D::Continuity::Tangent}));

    EXPECT_THROW(static_cast<void>(Spline3D::ellipse(center, xAxis, xAxis * 2.0F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Spline3D::ellipse(center, xAxis, yAxis, 0.0F, 0.0F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Spline3D::ellipse(center, xAxis, yAxis, 0.0F, 7.0F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Spline3D::arc(center, center + Vec3::up(), Vec3::up(), 1.0F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Spline3D::arc(center, xAxis, {}, 1.0F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Spline3D::arcThrough(center, center + xAxis, center + xAxis * 2.0F)), std::invalid_argument);

    // A NURBS curve may close only where it ends at its start.
    const Spline3D loop(orbit.getPoints(), {.kind = Spline3D::Kind::Nurbs, .closed = true, .weights = orbit.getWeights(), .knots = orbit.getKnots(), .degree = 2});
    EXPECT_NEAR(loop.getLength(), orbit.getLength(), 1e-4F);
}

TEST_F(Spline3DTest, FindsTheClosestPointAtARightAngle) {
    const Spline3D arc = quarterCircle();
    const Spline3D::ClosestPoint closest = arc.getClosestPoint({2.0F, 2.0F, 0.0F});
    expectNear(closest.point, {std::sqrt(0.5F), std::sqrt(0.5F), 0.0F}, 1e-4F);
    EXPECT_NEAR(closest.distance, 2.0F * std::sqrt(2.0F) - 1.0F, 1e-4F);
    EXPECT_NEAR(closest.t, 0.5F, 1e-3F);

    // A point past the end of an open curve is closest to that end, and a point on the curve lies at no distance.
    const Spline3D::ClosestPoint end = arc.getClosestPoint({3.0F, -2.0F, 0.0F});
    EXPECT_NEAR(end.t, 0.0F, 1e-6F);
    expectNear(end.point, {1.0F, 0.0F, 0.0F}, 1e-5F);
    EXPECT_NEAR(arc.getClosestPoint(arc.getPoint(0.3F)).distance, 0.0F, 1e-4F);

    const Spline3D track({{0.0F, 0.0F, 0.0F}, {10.0F, 0.0F, 0.0F}, {10.0F, 0.0F, -10.0F}, {0.0F, 0.0F, -10.0F}}, {.closed = true});
    const Spline3D::ClosestPoint aboveTrack = track.getClosestPoint({5.0F, 3.0F, 0.5F});
    EXPECT_NEAR(Vec3::dot(aboveTrack.point - Vec3{5.0F, 3.0F, 0.5F}, track.getTangent(aboveTrack.t)), 0.0F, 1e-2F);
}

// Parallel transport keeps the frames at right angles without spinning around the tangent, so a straight piece keeps its normal and a closed loop meets its first frame.
TEST_F(Spline3DTest, CarriesFramesWithoutTwist) {
    const Spline3D straight({{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -10.0F}});
    for (const CurveFrame3D& frame : straight.getFrames(5)) {
        expectNear(frame.tangent, Vec3::forward(), 1e-5F);
        expectNear(frame.normal, Vec3::up(), 1e-5F);
        expectNear(frame.binormal, Vec3::cross(Vec3::forward(), Vec3::up()), 1e-5F);
    }

    // A vertical piece runs along the up, so its first normal crosses the tangent along the axis of the world most across it.
    const std::vector<CurveFrame3D> rising = Spline3D({{0.0F, 0.0F, 0.0F}, {0.0F, 5.0F, 0.0F}}).getFrames(2);
    EXPECT_NEAR(Vec3::dot(rising.front().normal, Vec3::up()), 0.0F, 1e-6F);

    const Spline3D helix({{1.0F, 0.0F, 0.0F}, {0.0F, 0.5F, -1.0F}, {-1.0F, 1.0F, 0.0F}, {0.0F, 1.5F, 1.0F}, {1.0F, 2.0F, 0.0F}, {0.0F, 2.5F, -1.0F}});
    const std::vector<CurveFrame3D> frames = helix.getFrames(64);
    ASSERT_EQ(frames.size(), 64U);
    for (const CurveFrame3D& frame : frames) {
        EXPECT_NEAR(frame.tangent.getLength(), 1.0F, 1e-4F);
        EXPECT_NEAR(frame.normal.getLength(), 1.0F, 1e-4F);
        EXPECT_NEAR(Vec3::dot(frame.tangent, frame.normal), 0.0F, 1e-4F);
        EXPECT_NEAR(Vec3::dot(frame.binormal, frame.normal), 0.0F, 1e-4F);
    }

    for (std::size_t index = 1; index < frames.size(); ++index) {
        EXPECT_GT(Vec3::dot(frames[index].normal, frames[index - 1].normal), 0.9F) << index;
    }

    const Spline3D ring({{4.0F, 0.0F, 0.0F}, {0.0F, 2.0F, -4.0F}, {-4.0F, 0.0F, 0.0F}, {0.0F, -2.0F, 4.0F}}, {.closed = true});
    const std::vector<CurveFrame3D> around = ring.getFrames(48);
    expectNear(around.back().position, around.front().position, 1e-4F);
    expectNear(around.back().normal, around.front().normal, 1e-3F);
}

// Straight pieces, quadratic segments and the parameterizations and tension of Catmull-Rom curves all pass through the points they should.
TEST_F(Spline3DTest, BuildsLinesQuadraticSegmentsAndEveryCatmullRom) {
    const Spline3D line({{0.0F, 0.0F, 0.0F}, {3.0F, 0.0F, 0.0F}, {3.0F, 4.0F, 0.0F}}, {.kind = Spline3D::Kind::Linear});
    EXPECT_EQ(line.getDegree(), 1);
    EXPECT_NEAR(line.getLength(), 7.0F, 1e-4F);
    expectNear(line.getPoint(0.5F), {3.0F, 0.0F, 0.0F}, 1e-5F);
    const Spline3D square({{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, {.kind = Spline3D::Kind::Linear, .closed = true});
    EXPECT_NEAR(square.getLength(), 4.0F, 1e-4F);

    // A quadratic segment from (0, 0) through the control (1, 2) to (2, 0) peaks at a height of 1 halfway.
    const Spline3D arch({{0.0F, 0.0F, 0.0F}, {1.0F, 2.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, {3.0F, -2.0F, 0.0F}, {4.0F, 0.0F, 0.0F}}, {.kind = Spline3D::Kind::QuadraticBezier});
    EXPECT_EQ(arch.getDegree(), 2);
    EXPECT_EQ(arch.getSegmentCount(), 2U);
    expectNear(arch.getPoint(0.25F), {1.0F, 1.0F, 0.0F}, 1e-5F);
    expectNear(arch.getPoint(0.5F), {2.0F, 0.0F, 0.0F}, 1e-5F);
    EXPECT_THROW(Spline3D({{0.0F, 0.0F, 0.0F}, {1.0F, 2.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, {3.0F, 0.0F, 0.0F}}, {.kind = Spline3D::Kind::QuadraticBezier}), std::invalid_argument);

    const std::vector<Vec3> points{{0.0F, 0.0F, 0.0F}, {1.0F, 4.0F, 0.0F}, {6.0F, 4.5F, 1.0F}, {7.0F, 0.0F, 0.0F}};
    for (const float alpha : {0.0F, 0.5F, 1.0F}) {
        const Spline3D curve(points, {.alpha = alpha});
        for (std::size_t index = 0; index < points.size(); ++index) {
            expectNear(curve.getPoint(static_cast<float>(index) / 3.0F), points[index], 1e-4F);
        }
    }

    // A full tension pulls every tangent to nothing, so each segment runs straight between its points.
    const Spline3D taut(points, {.tension = 1.0F});
    expectNear(taut.getPoint(1.0F / 6.0F), (points[0] + points[1]) * 0.5F, 1e-4F);
    EXPECT_GT(Spline3D(points, {.alpha = 1.0F}).getLength(), taut.getLength());
    EXPECT_THROW(Spline3D(points, {.alpha = 2.0F}), std::invalid_argument);
    // Such a curve stops at its ends too, where it still leaves the first point and arrives at the last one.
    expectNear(taut.getTangent(0.0F), (points[1] - points[0]).getNormalized(), 1e-4F);
    expectNear(taut.getTangent(1.0F), (points.back() - points[points.size() - 2]).getNormalized(), 1e-4F);
    EXPECT_THROW(Spline3D(points, {.tension = -0.5F}), std::invalid_argument);
    EXPECT_THROW(Spline3D(points, {.kind = Spline3D::Kind::BSpline, .tension = 0.5F}), std::invalid_argument);

    // Evenly spaced points lie the same distance along the curve from each other.
    const std::vector<Vec3> spaced = Spline3D(points).sampleEvenly(5);
    ASSERT_EQ(spaced.size(), 5U);
    expectNear(spaced.front(), points.front(), 1e-5F);
    expectNear(spaced.back(), points.back(), 1e-4F);
}

// A path walks its curves one after another by distance and tells how smoothly each pair joins.
TEST_F(Spline3DTest, WalksPathsOfCurvesAndChecksTheirJoins) {
    const Spline3D first({{0.0F, 0.0F, 0.0F}, {10.0F, 0.0F, 0.0F}}, {.kind = Spline3D::Kind::Linear});
    const Spline3D second({{10.0F, 0.0F, 0.0F}, {20.0F, 0.0F, 0.0F}}, {.kind = Spline3D::Kind::Linear});
    const Spline3D corner({{20.0F, 0.0F, 0.0F}, {20.0F, 0.0F, -5.0F}}, {.kind = Spline3D::Kind::Linear});
    const CurvePath3D road({first, second, corner});
    EXPECT_NEAR(road.getLength(), 25.0F, 1e-3F);
    EXPECT_EQ(road.getJoins(), (std::vector<CurvePath3D::Continuity>{CurvePath3D::Continuity::Velocity, CurvePath3D::Continuity::Position}));
    expectNear(road.getPointAtDistance(15.0F), {15.0F, 0.0F, 0.0F}, 1e-3F);
    expectNear(road.getPointAtDistance(22.0F), {20.0F, 0.0F, -2.0F}, 1e-3F);
    expectNear(road.getTangentAtDistance(22.0F), Vec3::forward(), 1e-5F);
    expectNear(road.getPoint(1.0F), {20.0F, 0.0F, -5.0F}, 1e-3F);
    EXPECT_NEAR(road.getClosestPoint({12.0F, 3.0F, 0.0F}).distance, 3.0F, 1e-3F);
    EXPECT_NEAR(road.getClosestPoint({12.0F, 3.0F, 0.0F}).t, 12.0F / 25.0F, 1e-3F);
    EXPECT_EQ(road.sampleByDistance(5.0F).size(), 6U);
    EXPECT_EQ(road.getFrames(6).size(), 6U);

    const Spline3D half({{2.0F, 0.0F, 0.0F}, {2.0F, 0.0F, -2.0F}, {-2.0F, 0.0F, -2.0F}, {-2.0F, 0.0F, 0.0F}}, {.kind = Spline3D::Kind::Bezier});
    const Spline3D otherHalf({{-2.0F, 0.0F, 0.0F}, {-2.0F, 0.0F, 2.0F}, {2.0F, 0.0F, 2.0F}, {2.0F, 0.0F, 0.0F}}, {.kind = Spline3D::Kind::Bezier});
    const CurvePath3D loop({half, otherHalf}, true);
    EXPECT_EQ(loop.getJoins().size(), 2U);
    EXPECT_EQ(loop.getJoins()[0], CurvePath3D::Continuity::Velocity);
    expectNear(loop.getPointAtDistance(loop.getLength() + 0.5F), loop.getPointAtDistance(0.5F), 1e-4F);

    // The parameter of the closest point leads back to it on a path whose curves run at an uneven speed.
    const Spline3D uneven({{0.0F, 0.0F, 0.0F}, {0.5F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {10.0F, 0.0F, -6.0F}}, {.kind = Spline3D::Kind::Bezier});
    const CurvePath3D bend({uneven, Spline3D({{10.0F, 0.0F, -6.0F}, {20.0F, 0.0F, -6.0F}}, {.kind = Spline3D::Kind::Linear})});
    const CurvePath3D::ClosestPoint near = bend.getClosestPoint({3.0F, 1.0F, 0.0F});
    expectNear(bend.getPoint(near.t), near.point, 1e-2F);
    for (const float t : {0.0F, 0.2F, 0.7F, 1.0F}) {
        EXPECT_NEAR(uneven.getParameterAtDistance(uneven.getDistanceAtParameter(t)), t, 1e-4F);
    }

    EXPECT_THROW(CurvePath3D({}), std::invalid_argument);
    EXPECT_THROW(CurvePath3D({first, corner}), std::invalid_argument);
    EXPECT_THROW(CurvePath3D({first, second}, true), std::invalid_argument);
    EXPECT_EQ(core::EnumNames<CurvePath3D::Continuity>::fromName("tangent"), CurvePath3D::Continuity::Tangent);
}

// A NURBS surface of weights that draw circles makes a quarter of a cylinder, and a volume of degree 1 over a cube maps its parameters to the points of the cube.
TEST_F(Spline3DTest, EvaluatesNurbsSurfacesAndVolumes) {
    const float diagonal = std::sqrt(0.5F);
    const std::vector<Vec3> grid{{1.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {1.0F, 0.0F, -3.0F}, {1.0F, 1.0F, -3.0F}, {0.0F, 1.0F, -3.0F}};
    const NurbsSurface wall(grid, {.columns = 3, .weights = {1.0F, diagonal, 1.0F, 1.0F, diagonal, 1.0F}, .knotsU = {0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 1.0F}, .degreeU = 2, .degreeV = 1});
    EXPECT_EQ(wall.getRows(), 2U);
    for (const float u : {0.0F, 0.3F, 0.7F, 1.0F}) {
        for (const float v : {0.0F, 0.5F, 1.0F}) {
            const Vec3 point = wall.getPoint(u, v);
            EXPECT_NEAR(point.x * point.x + point.y * point.y, 1.0F, 1e-5F);
            EXPECT_NEAR(point.z, -3.0F * v, 1e-5F);
            const Vec3 normal = wall.getNormal(u, v);
            EXPECT_NEAR(std::fabs(Vec3::dot(normal, Vec3{point.x, point.y, 0.0F})), 1.0F, 1e-3F);
        }
    }

    const NurbsSurface::Derivatives along = wall.getDerivatives(0.5F, 0.5F);
    expectNear(along.alongV, {0.0F, 0.0F, -3.0F}, 1e-4F);
    EXPECT_THROW(NurbsSurface(grid, {.columns = 4}), std::invalid_argument);
    EXPECT_THROW(NurbsSurface(grid, {.columns = 3}), std::invalid_argument);
    EXPECT_THROW(NurbsSurface(grid, {.columns = 3, .weights = {1.0F}, .degreeU = 2, .degreeV = 1}), std::invalid_argument);

    std::vector<Vec3> cube;
    for (int z = 0; z < 2; ++z) {
        for (int y = 0; y < 2; ++y) {
            for (int x = 0; x < 2; ++x) {
                cube.push_back({static_cast<float>(x) * 2.0F, static_cast<float>(y) * 3.0F, static_cast<float>(z) * 4.0F});
            }
        }
    }

    const NurbsVolume block(cube, {.columns = 2, .rows = 2, .degreeU = 1, .degreeV = 1, .degreeW = 1});
    EXPECT_EQ(block.getLayers(), 2U);
    expectNear(block.getPoint(0.25F, 0.5F, 0.75F), {0.5F, 1.5F, 3.0F}, 1e-5F);
    EXPECT_THROW(NurbsVolume(cube, {.columns = 3, .rows = 2}), std::invalid_argument);
    EXPECT_THROW(NurbsVolume(cube, {.columns = 2, .rows = 2}), std::invalid_argument);
}

TEST_F(Spline3DTest, RefusesCurvesThatDoNotExist) {
    const std::vector<Vec3> two{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}};
    EXPECT_THROW(Spline3D({{0.0F, 0.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.closed = true}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::Bezier}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::BSpline, .closed = true}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.weights = {1.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::Nurbs}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::Nurbs, .closed = true, .degree = 1}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::Nurbs, .degree = 0}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::Nurbs, .weights = {1.0F}, .degree = 1}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::Nurbs, .weights = {1.0F, 0.0F}, .degree = 1}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::Nurbs, .knots = {0.0F, 0.0F, 1.0F}, .degree = 1}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::Nurbs, .knots = {0.0F, 1.0F, 0.5F, 1.0F}, .degree = 1}), std::invalid_argument);
    EXPECT_THROW(Spline3D(two, {.kind = Spline3D::Kind::Nurbs, .knots = {0.0F, 1.0F, 1.0F, 2.0F}, .degree = 1}), std::invalid_argument);

    const std::vector<Vec3> three{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}};
    EXPECT_THROW(Spline3D(three, {.kind = Spline3D::Kind::Nurbs, .knots = {0.0F, 0.0F, 0.5F, 0.5F, 1.0F, 1.0F}, .degree = 1}), std::invalid_argument);

    const Spline3D still({{2.0F, 2.0F, 2.0F}, {2.0F, 2.0F, 2.0F}});
    EXPECT_EQ(still.getLength(), 0.0F);
    EXPECT_THROW(static_cast<void>(still.getTangent(0.5F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(still.getFrames(3)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Spline3D(two).getFrames(1)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Spline3D(two).getFrames(4, {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Spline3D(two).sampleByDistance(0.0F)), std::invalid_argument);
    EXPECT_EQ(core::EnumNames<Spline3D::Kind>::fromName("nurbs"), Spline3D::Kind::Nurbs);
    EXPECT_EQ(core::EnumNames<Spline3D::Kind>::name(Spline3D::Kind::BSpline), "bSpline");
}

} // namespace haylen::math
