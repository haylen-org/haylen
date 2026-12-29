#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Noise2D.hpp"
#include "haylen/math/PoissonDisk2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::math {

TEST(EasingTest, EveryCurveStartsAtZeroAndEndsAtOne) {
    for (int index = 0; index <= static_cast<int>(Easing::Type::BounceInOut); ++index) {
        const auto curve = static_cast<Easing::Type>(index);
        EXPECT_NEAR(Easing::apply(curve, 0.0F), 0.0F, 1e-4F) << index;
        EXPECT_NEAR(Easing::apply(curve, 1.0F), 1.0F, 1e-4F) << index;
        EXPECT_NEAR(Easing::apply(curve, -1.0F), 0.0F, 1e-4F) << index;
        EXPECT_NEAR(Easing::apply(curve, 2.0F), 1.0F, 1e-4F) << index;
    }
}

// Every curve gives the same bits on every platform, so the tweens of the steps of a simulation write the same values on every machine, and a platform whose curves drift fails here.
TEST(EasingTest, EveryCurveGivesTheSameBitsOnEveryPlatform) {
    core::Fnv1a<std::uint64_t> hash;
    for (int index = 0; index <= static_cast<int>(Easing::Type::BounceInOut); ++index) {
        for (int point = 0; point <= 16; ++point) {
            const float value = Easing::apply(static_cast<Easing::Type>(index), static_cast<float>(point) / 16.0F);
            hash.mix(std::bit_cast<std::uint32_t>(value));
        }
    }

    EXPECT_EQ(hash.getValue(), 0x6B31797CEC6E51B7ULL);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Easing::apply(Easing::Type::SineInOut, 0.3F)), 0x3E530DD2U);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(Easing::apply(Easing::Type::ElasticOut, 0.3F)), 0x3F600000U);
}

TEST(EasingTest, CurvesHaveTheirCharacteristicShape) {
    EXPECT_FLOAT_EQ(Easing::apply(Easing::Type::Linear, 0.3F), 0.3F);
    EXPECT_LT(Easing::apply(Easing::Type::QuadIn, 0.5F), 0.5F);
    EXPECT_GT(Easing::apply(Easing::Type::QuadOut, 0.5F), 0.5F);
    EXPECT_NEAR(Easing::apply(Easing::Type::CubicInOut, 0.5F), 0.5F, 1e-5F);
    EXPECT_LT(Easing::apply(Easing::Type::BackIn, 0.2F), 0.0F);
    EXPECT_GT(Easing::apply(Easing::Type::BackOut, 0.8F), 1.0F);
    EXPECT_GT(Easing::apply(Easing::Type::ElasticOut, 0.1F), 1.0F);

    for (const float t : {0.1F, 0.3F, 0.5F, 0.7F, 0.95F}) {
        EXPECT_GE(Easing::apply(Easing::Type::BounceOut, t), 0.0F);
        EXPECT_LE(Easing::apply(Easing::Type::BounceOut, t), 1.0F);
    }
}

TEST(EasingTest, BouncesLandOnTheEndValue) {
    for (const float landing : {1.0F, 2.0F, 2.5F}) {
        EXPECT_NEAR(Easing::apply(Easing::Type::BounceOut, landing / 2.75F), 1.0F, 1e-5F) << landing;
    }

    EXPECT_NEAR(Easing::apply(Easing::Type::BounceOut, 2.25F / 2.75F), 0.9375F, 1e-5F);
}

TEST(EasingTest, ParametersOnlyShapeTheBackAndElasticCurves) {
    EXPECT_FLOAT_EQ(Easing::apply(Easing::Type::QuadIn, 0.5F, 3.0F, 0.5F), Easing::apply(Easing::Type::QuadIn, 0.5F));
    EXPECT_LT(Easing::apply(Easing::Type::BackIn, 0.2F, 3.0F, 0.0F), Easing::apply(Easing::Type::BackIn, 0.2F));
}

TEST(EasingTest, StepsJumpWhereTheirPositionSays) {
    EXPECT_FLOAT_EQ(Easing::steps(0.5F, 4, Easing::StepPosition::End), 0.5F);
    EXPECT_FLOAT_EQ(Easing::steps(0.0F, 4, Easing::StepPosition::Start), 0.25F);
    EXPECT_FLOAT_EQ(Easing::steps(0.0F, 4, Easing::StepPosition::Both), 0.2F);
    EXPECT_FLOAT_EQ(Easing::steps(0.5F, 4, Easing::StepPosition::Both), 0.6F);
    EXPECT_FLOAT_EQ(Easing::steps(0.5F, 4, Easing::StepPosition::None), 2.0F / 3.0F);
    EXPECT_FLOAT_EQ(Easing::steps(1.0F, 4, Easing::StepPosition::None), 1.0F);
}

// The x of this curve starts flat, which stops the Newton steps at once, and bisection still finds where the curve reaches the time.
TEST(EasingTest, SolvesBezierCurvesThatStartFlat) {
    EXPECT_NEAR(Easing::cubicBezier(1e-4F, 0.0F, 0.0F, 0.0F, 0.0F), 1e-4F, 1e-6F);
}

TEST(RandomTest, IsDeterministicPerSeed) {
    Random first(42);
    Random second(42);
    for (int index = 0; index < 100; ++index) {
        EXPECT_EQ(first.nextU64(), second.nextU64());
    }

    second.reseed(7);
    Random third(7);
    EXPECT_EQ(second.nextU32(), third.nextU32());
}

TEST(RandomTest, RangesStayInBounds) {
    Random random(1);
    for (int index = 0; index < 1000; ++index) {
        const float value = random.nextFloat();
        EXPECT_GE(value, 0.0F);
        EXPECT_LT(value, 1.0F);

        const int integer = random.range(-3, 3);
        EXPECT_GE(integer, -3);
        EXPECT_LE(integer, 3);

        const float real = random.range(5.0F, 6.0F);
        EXPECT_GE(real, 5.0F);
        EXPECT_LE(real, 6.0F);
    }

    EXPECT_EQ(random.range(5, 5), 5);
    EXPECT_EQ(random.range(9, 2), 9);
    EXPECT_FALSE(random.chance(0.0F));
    EXPECT_TRUE(random.chance(1.0F));
}

TEST(RandomTest, WeightedIndexFollowsWeights) {
    Random random(3);
    const std::array<float, 3> weights{0.0F, 1.0F, 0.0F};
    for (int index = 0; index < 50; ++index) {
        EXPECT_EQ(random.weightedIndex(weights), 1U);
    }

    EXPECT_THROW(static_cast<void>(random.weightedIndex(std::span<const float>{})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(random.weightedIndex(std::array<float, 2>{0.0F, 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(random.weightedIndex(std::array<float, 2>{2.0F, -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(random.weightedIndex(std::array<float, 2>{1.0F, std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);
}

TEST(RandomTest, ShufflePreservesElements) {
    Random random(9);
    std::array<int, 8> values{1, 2, 3, 4, 5, 6, 7, 8};
    random.shuffle(std::span<int>(values));
    std::sort(values.begin(), values.end());
    EXPECT_EQ(values, (std::array<int, 8>{1, 2, 3, 4, 5, 6, 7, 8}));
}

TEST(NoiseTest, IsDeterministicAndBounded) {
    const Noise2D noise(12);
    const Noise2D same(12);
    for (float x = -5.0F; x < 5.0F; x += 0.37F) {
        for (float y = -5.0F; y < 5.0F; y += 0.41F) {
            EXPECT_EQ(noise.simplex(x, y), same.simplex(x, y));
            EXPECT_GE(noise.perlin(x, y), -1.5F);
            EXPECT_LE(noise.perlin(x, y), 1.5F);
            EXPECT_GE(noise.fractal(x, y, {}), -1.0F);
            EXPECT_LE(noise.fractal(x, y, {}), 1.0F);
        }
    }

    EXPECT_EQ(noise.fractal(1.0F, 1.0F, {.octaves = 0}), 0.0F);
    EXPECT_NE(Noise2D(1).simplex(0.3F, 0.7F), Noise2D(2).simplex(0.3F, 0.7F));
}

// The lattice of the noise repeats every 256 units, so a coordinate far beyond the range of an integer still lands on its cell, and one that is not a number gives no number.
TEST(NoiseTest, SamplesCoordinatesOfAnySize) {
    const Noise2D noise(12);
    EXPECT_EQ(noise.perlin(1e10F, 0.5F), noise.perlin(0.0F, 0.5F));
    EXPECT_EQ(noise.perlin(-1e10F, 0.5F), noise.perlin(0.0F, 0.5F));
    EXPECT_TRUE(std::isnan(noise.perlin(std::numeric_limits<float>::quiet_NaN(), 0.5F)));
    EXPECT_TRUE(std::isnan(noise.simplex(std::numeric_limits<float>::infinity(), 0.5F)));
    EXPECT_TRUE(std::isfinite(noise.cellular(1e30F, -1e30F).nearest));
}

TEST(EasingTest, StepsOfAProgressThatIsNotANumberAreNotANumber) {
    EXPECT_TRUE(std::isnan(Easing::steps(std::numeric_limits<float>::quiet_NaN(), 4, Easing::StepPosition::End)));
    EXPECT_EQ(Easing::steps(1.0F, std::numeric_limits<int>::max(), Easing::StepPosition::Both), 1.0F);
}

TEST(GeometryTest, CirclesAndSegments) {
    const Circle2D circle{Vec2{}, 5.0F};
    EXPECT_TRUE(circle.contains(Vec2(3.0F, 4.0F)));
    EXPECT_FALSE(circle.contains(Vec2(4.0F, 4.0F)));
    EXPECT_EQ(circle.getBounds(), (Rect2D{-5.0F, -5.0F, 10.0F, 10.0F}));
    EXPECT_TRUE(Geometry2D::intersects(circle, Circle2D{Vec2(9.0F, 0.0F), 4.0F}));
    EXPECT_FALSE(Geometry2D::intersects(circle, Circle2D{Vec2(10.0F, 0.0F), 4.0F}));
    EXPECT_TRUE(Geometry2D::intersects(circle, Rect2D{4.0F, -1.0F, 2.0F, 2.0F}));
    EXPECT_FALSE(Geometry2D::intersects(circle, Rect2D{6.0F, 6.0F, 2.0F, 2.0F}));

    const Segment2D horizontal{Vec2(-1.0F, 0.0F), Vec2(1.0F, 0.0F)};
    const Segment2D vertical{Vec2(0.0F, -1.0F), Vec2(0.0F, 1.0F)};
    EXPECT_EQ(Geometry2D::intersection(horizontal, vertical), Vec2{});
    EXPECT_FALSE(Geometry2D::intersection(horizontal, Segment2D{Vec2(-1.0F, 1.0F), Vec2(1.0F, 1.0F)}).has_value());
    EXPECT_FALSE(Geometry2D::intersection(horizontal, Segment2D{Vec2(2.0F, -1.0F), Vec2(2.0F, 1.0F)}).has_value());
    EXPECT_EQ(Geometry2D::closestPoint(horizontal, Vec2(5.0F, 3.0F)), Vec2(1.0F, 0.0F));
    EXPECT_EQ(Geometry2D::closestPoint(Segment2D{Vec2(1.0F, 1.0F), Vec2(1.0F, 1.0F)}, Vec2{}), Vec2(1.0F, 1.0F));
    EXPECT_FLOAT_EQ(Geometry2D::distanceToSegment(horizontal, Vec2(0.0F, 2.0F)), 2.0F);
}

TEST(GeometryTest, Polygons) {
    const std::array<Vec2, 4> square{Vec2(0.0F, 0.0F), Vec2(10.0F, 0.0F), Vec2(10.0F, 10.0F), Vec2(0.0F, 10.0F)};
    EXPECT_TRUE(Geometry2D::contains(square, Vec2(5.0F, 5.0F)));
    EXPECT_FALSE(Geometry2D::contains(square, Vec2(15.0F, 5.0F)));
    EXPECT_FLOAT_EQ(Geometry2D::signedArea(square), 100.0F);
    EXPECT_EQ(Geometry2D::centroid(square), Vec2(5.0F, 5.0F));
    EXPECT_TRUE(Geometry2D::isConvex(square));
    EXPECT_EQ(Geometry2D::bounds(square), (Rect2D{0.0F, 0.0F, 10.0F, 10.0F}));
    EXPECT_EQ(Geometry2D::bounds(std::span<const Vec2>{}), Rect2D{});

    const std::array<Vec2, 5> arrow{Vec2(0.0F, 0.0F), Vec2(10.0F, 0.0F), Vec2(5.0F, 3.0F), Vec2(10.0F, 10.0F), Vec2(0.0F, 10.0F)};
    EXPECT_FALSE(Geometry2D::isConvex(arrow));
    EXPECT_FALSE(Geometry2D::isConvex(std::span<const Vec2>(square.data(), 2)));

    const std::array<Vec2, 3> line{Vec2(0.0F, 0.0F), Vec2(1.0F, 1.0F), Vec2(2.0F, 2.0F)};
    EXPECT_EQ(Geometry2D::centroid(line), Vec2(1.0F, 1.0F));
    EXPECT_EQ(Geometry2D::centroid(std::span<const Vec2>{}), Vec2{});
}

TEST(GeometryTest, StarsThatTurnOneWayAreNotConvex) {
    std::vector<Vec2> hexagon;
    std::vector<Vec2> pentagram;

    for (int index = 0; index < 6; ++index) {
        hexagon.push_back(Vec2::fromAngle(Math::kTau * static_cast<float>(index) / 6.0F, 10.0F));
    }

    for (int index = 0; index < 5; ++index) {
        pentagram.push_back(Vec2::fromAngle(Math::kTau * static_cast<float>(index * 2) / 5.0F, 10.0F));
    }

    EXPECT_TRUE(Geometry2D::isConvex(hexagon));
    EXPECT_FALSE(Geometry2D::isConvex(pentagram));
    std::reverse(hexagon.begin(), hexagon.end());
    std::reverse(pentagram.begin(), pentagram.end());
    EXPECT_TRUE(Geometry2D::isConvex(hexagon));
    EXPECT_FALSE(Geometry2D::isConvex(pentagram));
}

TEST(GeometryTest, ConvexHullDropsInteriorPoints) {
    const std::array<Vec2, 6> points{Vec2(0.0F, 0.0F), Vec2(4.0F, 0.0F), Vec2(4.0F, 4.0F), Vec2(0.0F, 4.0F), Vec2(2.0F, 2.0F), Vec2(4.0F, 0.0F)};
    const std::vector<Vec2> hull = Geometry2D::convexHull(points);
    EXPECT_EQ(hull.size(), 4U);
    EXPECT_GT(Geometry2D::signedArea(hull), 0.0F);
    EXPECT_EQ(Geometry2D::convexHull(std::span<const Vec2>(points.data(), 2)).size(), 2U);

    // A point with a NaN coordinate is left out instead of breaking the sort.
    const std::array<Vec2, 5> withNaN{Vec2(0.0F, 0.0F), Vec2(4.0F, 0.0F), Vec2(std::numeric_limits<float>::quiet_NaN(), 2.0F), Vec2(4.0F, 4.0F), Vec2(0.0F, 4.0F)};
    EXPECT_EQ(Geometry2D::convexHull(withNaN).size(), 4U);
}

TEST(GeometryTest, TriangulatesConcavePolygonsInEitherWinding) {
    std::vector<Vec2> arrow{Vec2(0.0F, 0.0F), Vec2(10.0F, 0.0F), Vec2(5.0F, 3.0F), Vec2(10.0F, 10.0F), Vec2(0.0F, 10.0F)};
    const auto triangles = Geometry2D::triangulate(arrow);
    ASSERT_EQ(triangles.size(), 9U);

    float area = 0.0F;
    for (std::size_t index = 0; index < triangles.size(); index += 3) {
        const std::array<Vec2, 3> triangle{arrow[triangles[index]], arrow[triangles[index + 1]], arrow[triangles[index + 2]]};
        EXPECT_GT(Geometry2D::signedArea(triangle), 0.0F);
        area += Geometry2D::signedArea(triangle);
    }

    EXPECT_NEAR(area, Geometry2D::signedArea(arrow), 1e-3F);

    std::reverse(arrow.begin(), arrow.end());
    EXPECT_EQ(Geometry2D::triangulate(arrow).size(), 9U);
    EXPECT_TRUE(Geometry2D::triangulate(std::span<const Vec2>(arrow.data(), 2)).empty());
}

TEST(PoissonDiskTest, RefusesAnAreaWithEdgesThatAreNotFinite) {
    Random random(5);
    const float infinity = std::numeric_limits<float>::infinity();

    for (const Rect2D area : {Rect2D{-infinity, 0.0F, 100.0F, 100.0F}, Rect2D{0.0F, 0.0F, 100.0F, std::numeric_limits<float>::quiet_NaN()}}) {
        try {
            static_cast<void>(PoissonDisk2D::sample({.area = area, .minimumDistance = 10.0F}, random));
            ADD_FAILURE() << "An area without finite edges must be refused.";
        } catch (const std::invalid_argument& error) {
            EXPECT_STREQ(error.what(), "Poisson sampling needs an area whose edges are finite.");
        }
    }
}

TEST(PoissonDiskTest, KeepsMinimumDistanceAndPredicate) {
    Random random(5);
    const PoissonDisk2D::Options options{
        .area = Rect2D{0.0F, 0.0F, 500.0F, 300.0F},
        .minimumDistance = 40.0F,
        .accept = [](Vec2 point) { return point.x < 400.0F; },
    };
    const std::vector<Vec2> points = PoissonDisk2D::sample(options, random);

    ASSERT_GT(points.size(), 20U);

    for (std::size_t first = 0; first < points.size(); ++first) {
        EXPECT_LT(points[first].x, 400.0F);
        EXPECT_TRUE(options.area.contains(points[first]));

        for (std::size_t second = first + 1; second < points.size(); ++second) {
            EXPECT_GE(Vec2::distance(points[first], points[second]), 40.0F - 1e-3F);
        }
    }
}

TEST(PoissonDiskTest, FillsEveryPartOfAnAreaThatIsSplit) {
    const Rect2D area{0.0F, 0.0F, 600.0F, 300.0F};
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        // A river far wider than the growth of a point keeps the two banks apart.
        Random random(seed);
        const std::vector<Vec2> banks = PoissonDisk2D::sample({.area = area, .minimumDistance = 20.0F, .accept = [](Vec2 point) { return point.x < 200.0F || point.x > 400.0F; }}, random);
        const auto left = std::ranges::count_if(banks, [](Vec2 point) { return point.x < 200.0F; });
        EXPECT_GT(left, 60);
        EXPECT_GT(static_cast<std::ptrdiff_t>(banks.size()) - left, 60);

        // A small clearing of a large area takes points whatever the first tries hit.
        const std::vector<Vec2> clearing = PoissonDisk2D::sample({.area = area, .minimumDistance = 10.0F, .accept = [](Vec2 point) { return Vec2::distance(point, {500.0F, 80.0F}) < 15.0F; }}, random);
        EXPECT_GE(clearing.size(), 2U);

        for (std::size_t first = 0; first < banks.size(); ++first) {
            for (std::size_t second = first + 1; second < banks.size(); ++second) {
                EXPECT_GE(Vec2::distance(banks[first], banks[second]), 20.0F - 1e-3F);
            }
        }
    }
}

TEST(PoissonDiskTest, RejectsDegenerateInput) {
    Random random(5);
    EXPECT_TRUE(PoissonDisk2D::sample(PoissonDisk2D::Options{.area = Rect2D{}}, random).empty());
    EXPECT_TRUE(PoissonDisk2D::sample(PoissonDisk2D::Options{.area = Rect2D{0.0F, 0.0F, 10.0F, 10.0F}, .minimumDistance = 0.0F}, random).empty());

    const PoissonDisk2D::Options nothingAccepted{.area = Rect2D{0.0F, 0.0F, 10.0F, 10.0F}, .accept = [](Vec2) { return false; }};
    EXPECT_TRUE(PoissonDisk2D::sample(nothingAccepted, random).empty());
    EXPECT_THROW(static_cast<void>(PoissonDisk2D::sample(PoissonDisk2D::Options{.area = Rect2D{0.0F, 0.0F, 2000.0F, 2000.0F}, .minimumDistance = 0.01F}, random)), std::invalid_argument);
}

TEST(PoissonDiskTest, BoundsHugeDistancesAndRejectsOnesThatAreNotFinite) {
    Random random(5);
    const Rect2D area{0.0F, 0.0F, 100.0F, 100.0F};

    // The largest distances reach far beyond any `int` number of cells, and the search stays within the grid.
    for (const float maximum : {1e30F, std::numeric_limits<float>::max()}) {
        const std::vector<Vec2> points = PoissonDisk2D::sample(PoissonDisk2D::Options{.area = area, .minimumDistance = 10.0F, .maximumDistance = maximum, .distance = [](Vec2) { return 10.0F; }}, random);
        ASSERT_GT(points.size(), 10U);

        for (std::size_t first = 0; first < points.size(); ++first) {
            for (std::size_t second = first + 1; second < points.size(); ++second) {
                EXPECT_GE(Vec2::distance(points[first], points[second]), 10.0F - 1e-3F);
            }
        }
    }

    const float infinity = std::numeric_limits<float>::infinity();
    EXPECT_THROW(static_cast<void>(PoissonDisk2D::sample(PoissonDisk2D::Options{.area = area, .minimumDistance = 10.0F, .maximumDistance = infinity, .distance = [](Vec2) { return 10.0F; }}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(PoissonDisk2D::sample(PoissonDisk2D::Options{.area = area, .minimumDistance = 10.0F, .maximumDistance = 20.0F, .distance = [](Vec2) { return std::numeric_limits<float>::quiet_NaN(); }}, random)), std::invalid_argument);
}

TEST(NoiseTest, CellularMeasuresTheDistanceToFeaturePoints) {
    const Noise2D noise(5);
    const Noise2D::Cellular same = noise.cellular(3.25F, 7.5F);
    const Noise2D::Cellular again = Noise2D(5).cellular(3.25F, 7.5F);
    EXPECT_EQ(same.nearest, again.nearest);
    EXPECT_EQ(same.cell, again.cell);

    float closest = 10.0F;
    for (int step = 0; step < 400; ++step) {
        const Noise2D::Cellular value = noise.cellular(static_cast<float>(step % 20) * 0.37F, static_cast<float>(step / 20) * 0.41F);
        EXPECT_GE(value.nearest, 0.0F);
        EXPECT_LE(value.nearest, value.second);
        EXPECT_LT(value.nearest, 1.5F);
        EXPECT_GE(value.cell, 0.0F);
        EXPECT_LT(value.cell, 1.0F);
        closest = std::min(closest, value.nearest);
    }

    EXPECT_LT(closest, 0.2F);
}

TEST(NoiseTest, WarpMovesPointsWithinTheAmplitude) {
    const Noise2D noise(9);
    float moved = 0.0F;
    for (int step = 0; step < 100; ++step) {
        const Vec2 point{static_cast<float>(step) * 1.3F, static_cast<float>(step) * 0.7F};
        const Vec2 warped = noise.warp(point.x, point.y, 5.0F, 0.1F);
        EXPECT_LE(std::fabs(warped.x - point.x), 5.0F);
        EXPECT_LE(std::fabs(warped.y - point.y), 5.0F);
        moved += Vec2::distance(point, warped);
    }

    EXPECT_GT(moved, 10.0F);
    EXPECT_EQ(noise.warp(2.0F, 3.0F, 4.0F), Noise2D(9).warp(2.0F, 3.0F, 4.0F));
}

TEST(PoissonDiskTest, VariesTheSpacingWithADistanceMap) {
    Random random(21);
    PoissonDisk2D::Options options{.area = {0.0F, 0.0F, 400.0F, 200.0F}, .minimumDistance = 10.0F, .maximumDistance = 30.0F};
    // Points crowd on the left, where the map asks for the minimum distance, and spread out to the right.
    options.distance = [](Vec2 point) { return point.x < 200.0F ? 10.0F : 30.0F; };
    const std::vector<Vec2> points = PoissonDisk2D::sample(options, random);

    std::size_t left = 0;
    for (std::size_t first = 0; first < points.size(); ++first) {
        left += points[first].x < 200.0F ? 1U : 0U;

        for (std::size_t second = first + 1; second < points.size(); ++second) {
            const float limit = points[first].x < 200.0F && points[second].x < 200.0F ? 10.0F : 30.0F;
            EXPECT_GE(Vec2::distance(points[first], points[second]), limit - 1e-3F);
        }
    }

    EXPECT_GT(left, (points.size() - left) * 4);

    options.maximumDistance = 5.0F;
    EXPECT_THROW(static_cast<void>(PoissonDisk2D::sample(options, random)), std::invalid_argument);
}

} // namespace haylen::math
