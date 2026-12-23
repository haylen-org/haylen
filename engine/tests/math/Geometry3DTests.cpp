#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/Capsule3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Geometry3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Triangle3D.hpp"

namespace haylen::math {

class Geometry3DTest : public ::testing::Test {
  protected:
    static Ray3D down(float x, float z) {
        return Ray3D::between({x, 10.0F, z}, {x, -10.0F, z});
    }

    // Returns the gap between the shadows of two boxes on a unit axis, which is negative where the shadows overlap.
    static float separation(const Obb3D& first, const Obb3D& second, Vec3 axis) {
        // clang-format off
        const auto reach = [axis](const Obb3D& box) {
            const Mat3 axes = box.getAxes();
            return box.halfExtents.x * std::fabs(Vec3::dot(axes.getColumn(0), axis)) + box.halfExtents.y * std::fabs(Vec3::dot(axes.getColumn(1), axis)) + box.halfExtents.z * std::fabs(Vec3::dot(axes.getColumn(2), axis));
        };
        // clang-format on
        return std::fabs(Vec3::dot(second.center - first.center, axis)) - reach(first) - reach(second);
    }
};

TEST_F(Geometry3DTest, HitsTrianglesFromBothSidesWithTheirNormal) {
    const Triangle3D floor{{-1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 1.0F}, {0.0F, 0.0F, -1.0F}};
    const std::optional<RayHit3D> hit = Geometry3D::raycast(down(0.0F, 0.0F), floor);
    ASSERT_TRUE(hit.has_value());
    EXPECT_FLOAT_EQ(hit->distance, 10.0F);
    EXPECT_FLOAT_EQ(hit->fraction, 0.5F);
    EXPECT_EQ(hit->point, Vec3(0.0F, 0.0F, 0.0F));
    EXPECT_EQ(hit->normal, Vec3::up());

    const std::optional<RayHit3D> below = Geometry3D::raycast(Ray3D::between({0.0F, -5.0F, 0.0F}, {0.0F, 5.0F, 0.0F}), floor);
    ASSERT_TRUE(below.has_value());
    EXPECT_EQ(below->normal, -Vec3::up());
    EXPECT_FALSE(Geometry3D::raycast(down(3.0F, 0.0F), floor).has_value());
    EXPECT_FALSE(Geometry3D::raycast(Ray3D::between({0.0F, 10.0F, 0.0F}, {0.0F, 5.0F, 0.0F}), floor).has_value());
    EXPECT_FALSE(Geometry3D::raycast(Ray3D{{0.0F, 1.0F, 0.0F}, {1.0F, 0.0F, 0.0F}}, floor).has_value());
    EXPECT_EQ(floor.getNormal(), Vec3::up());
    EXPECT_THROW(static_cast<void>(Triangle3D{}.getNormal()), std::invalid_argument);

    // The corners of this sliver lie on one line up to the rounding of floats, so it has no normal, though rounding opens a gap between its edges as the ray sees them.
    const Triangle3D sliver{{-0.0428708977997303F, 0.27548089623451233F, 0.20063097774982452F}, {0.29697489738464355F, -0.0696989893913269F, 0.22017177939414978F}, {0.4782504737377167F, -0.2538197934627533F, 0.2305949479341507F}};
    EXPECT_FALSE(Geometry3D::raycast(Ray3D{{0.12705200910568237F, 0.10289095342159271F, 5.0F}, {0.0F, 0.0F, -1.0F}}, sliver).has_value());
}

TEST_F(Geometry3DTest, LetsNoRaySlipBetweenTrianglesThatShareAnEdge) {
    const Vec3 a{-1.0F, 0.0F, -1.0F};
    const Vec3 b{1.0F, 0.0F, -1.0F};
    const Vec3 c{1.0F, 0.0F, 1.0F};
    const Vec3 d{-1.0F, 0.0F, 1.0F};
    const std::array<Triangle3D, 2> quad{{{a, c, b}, {a, d, c}}};

    Random random(3);
    for (int index = 0; index < 2000; ++index) {
        const float along = random.range(-0.999F, 0.999F);
        const Ray3D ray = Ray3D::between({along + random.range(-1e-3F, 1e-3F), 5.0F, along}, {along, -5.0F, along});
        const bool hitsOne = Geometry3D::raycast(ray, quad[0]).has_value() || Geometry3D::raycast(ray, quad[1]).has_value();
        EXPECT_TRUE(hitsOne) << index;
    }
}

TEST_F(Geometry3DTest, HitsBoxesAtTheFaceTheyEnter) {
    const Box3D box{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}};
    const std::optional<RayHit3D> side = Geometry3D::raycast(Ray3D::between({-5.0F, 0.0F, 0.0F}, {5.0F, 0.0F, 0.0F}), box);
    ASSERT_TRUE(side.has_value());
    EXPECT_FLOAT_EQ(side->distance, 4.0F);
    EXPECT_EQ(side->normal, Vec3(-1.0F, 0.0F, 0.0F));

    const std::optional<RayHit3D> grazing = Geometry3D::raycast(Ray3D::between({-5.0F, 1.0F, 0.0F}, {5.0F, 1.0F, 0.0F}), box);
    ASSERT_TRUE(grazing.has_value());
    EXPECT_FLOAT_EQ(grazing->distance, 4.0F);
    EXPECT_FALSE(Geometry3D::raycast(Ray3D::between({-5.0F, 1.001F, 0.0F}, {5.0F, 1.001F, 0.0F}), box).has_value());

    const std::optional<RayHit3D> corner = Geometry3D::raycast(Ray3D::between({2.0F, 2.0F, 2.0F}, {0.0F, 0.0F, 0.0F}), box);
    ASSERT_TRUE(corner.has_value());
    EXPECT_NEAR(corner->distance, std::sqrt(3.0F), 1e-5F);

    const std::optional<RayHit3D> inside = Geometry3D::raycast(Ray3D::between({0.0F, 0.0F, 0.0F}, {5.0F, 0.0F, 0.0F}), box);
    ASSERT_TRUE(inside.has_value());
    EXPECT_EQ(inside->distance, 0.0F);
    EXPECT_EQ(inside->fraction, 0.0F);
    EXPECT_TRUE(inside->normal.isZero());

    const std::optional<RayHit3D> endless = Geometry3D::raycast(Ray3D{{-5.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}}, box);
    ASSERT_TRUE(endless.has_value());
    EXPECT_FLOAT_EQ(endless->distance, 4.0F);
    EXPECT_EQ(endless->fraction, 0.0F);
    EXPECT_FALSE(Geometry3D::raycast(Ray3D::between({-5.0F, 0.0F, 0.0F}, {-3.0F, 0.0F, 0.0F}), box).has_value());

    const Obb3D turned{{10.0F, 0.0F, 0.0F}, Quat::fromAxisAngle(Vec3::up(), Math::kPi / 4.0F), {1.0F, 1.0F, 1.0F}};
    const std::optional<RayHit3D> diamond = Geometry3D::raycast(Ray3D::between({0.0F, 0.0F, 0.0F}, {20.0F, 0.0F, 0.0F}), turned);
    ASSERT_TRUE(diamond.has_value());
    EXPECT_NEAR(diamond->distance, 10.0F - std::sqrt(2.0F), 1e-4F);
    EXPECT_TRUE(Vec3::approximately(diamond->normal, Vec3(-1.0F, 0.0F, 1.0F).getNormalized(), 1e-4F) || Vec3::approximately(diamond->normal, Vec3(-1.0F, 0.0F, -1.0F).getNormalized(), 1e-4F));
}

TEST_F(Geometry3DTest, HitsSpheresPlanesAndCapsules) {
    const std::optional<RayHit3D> ball = Geometry3D::raycast(Ray3D::between({0.0F, 0.0F, 10.0F}, {0.0F, 0.0F, -10.0F}), Sphere3D{{}, 2.0F});
    ASSERT_TRUE(ball.has_value());
    EXPECT_FLOAT_EQ(ball->distance, 8.0F);
    EXPECT_EQ(ball->normal, Vec3(0.0F, 0.0F, 1.0F));
    const std::optional<RayHit3D> grazing = Geometry3D::raycast(Ray3D::between({2.0F, 0.0F, 10.0F}, {2.0F, 0.0F, -10.0F}), Sphere3D{{}, 2.0F});
    ASSERT_TRUE(grazing.has_value());
    EXPECT_NEAR(grazing->distance, 10.0F, 1e-4F);
    EXPECT_FALSE(Geometry3D::raycast(Ray3D::between({2.1F, 0.0F, 10.0F}, {2.1F, 0.0F, -10.0F}), Sphere3D{{}, 2.0F}).has_value());

    // A small ball and a thin pole far away are hit where they are, although the square of the distance has no room for their radius.
    const Vec3 aim = Vec3{3.0F, 1.0F, -2.0F}.getNormalized();
    const std::optional<RayHit3D> distant = Geometry3D::raycast(Ray3D{{}, aim}, Sphere3D{aim * 10000.0F, 0.5F});
    ASSERT_TRUE(distant.has_value());
    EXPECT_NEAR(distant->distance, 9999.5F, 0.01F);
    EXPECT_TRUE(Vec3::approximately(distant->normal, -aim, 0.01F));
    const Vec3 pole = aim * 10000.0F;
    const std::optional<RayHit3D> thin = Geometry3D::raycast(Ray3D{{}, aim}, Capsule3D{pole - Vec3::up() * 20.0F, pole + Vec3::up() * 20.0F, 0.5F});
    ASSERT_TRUE(thin.has_value());
    EXPECT_NEAR(thin->distance, 10000.0F - 0.5F * std::sqrt(14.0F / 13.0F), 0.02F);

    const Plane3D ground = Plane3D::fromPoint(Vec3::up(), {0.0F, 1.0F, 0.0F});
    const std::optional<RayHit3D> land = Geometry3D::raycast(down(3.0F, 4.0F), ground);
    ASSERT_TRUE(land.has_value());
    EXPECT_FLOAT_EQ(land->distance, 9.0F);
    EXPECT_EQ(land->normal, Vec3::up());
    EXPECT_FALSE(Geometry3D::raycast(Ray3D{{0.0F, 5.0F, 0.0F}, Vec3::right()}, ground).has_value());

    const Capsule3D body{{0.0F, 0.0F, 0.0F}, {0.0F, 2.0F, 0.0F}, 0.5F};
    const std::optional<RayHit3D> side = Geometry3D::raycast(Ray3D::between({5.0F, 1.0F, 0.0F}, {-5.0F, 1.0F, 0.0F}), body);
    ASSERT_TRUE(side.has_value());
    EXPECT_NEAR(side->distance, 4.5F, 1e-5F);
    EXPECT_TRUE(Vec3::approximately(side->normal, Vec3::right()));
    const std::optional<RayHit3D> top = Geometry3D::raycast(down(0.0F, 0.0F), body);
    ASSERT_TRUE(top.has_value());
    EXPECT_NEAR(top->distance, 7.5F, 1e-5F);
    EXPECT_TRUE(Vec3::approximately(top->normal, Vec3::up()));
    EXPECT_FALSE(Geometry3D::raycast(down(0.6F, 0.0F), body).has_value());
    EXPECT_EQ(Geometry3D::raycast(Ray3D::between({0.0F, 1.0F, 0.0F}, {5.0F, 1.0F, 0.0F}), body)->distance, 0.0F);
}

TEST_F(Geometry3DTest, SeparatesOrientedBoxesOnTheirAxes) {
    const Obb3D first{{}, Quat::identity(), {1.0F, 1.0F, 1.0F}};
    EXPECT_TRUE(Geometry3D::intersects(first, Obb3D{{1.9F, 0.0F, 0.0F}, Quat::identity(), {1.0F, 1.0F, 1.0F}}));
    EXPECT_FALSE(Geometry3D::intersects(first, Obb3D{{2.1F, 0.0F, 0.0F}, Quat::identity(), {1.0F, 1.0F, 1.0F}}));

    const Obb3D diamond{{2.3F, 0.0F, 0.0F}, Quat::fromAxisAngle(Vec3::up(), Math::kPi / 4.0F), {1.0F, 1.0F, 1.0F}};
    EXPECT_TRUE(Geometry3D::intersects(first, diamond));
    const Obb3D farDiamond{{2.5F, 0.0F, 0.0F}, Quat::fromAxisAngle(Vec3::up(), Math::kPi / 4.0F), {1.0F, 1.0F, 1.0F}};
    EXPECT_FALSE(Geometry3D::intersects(first, farDiamond));

    EXPECT_TRUE(diamond.contains({2.3F + 1.3F, 0.0F, 0.0F}));
    EXPECT_FALSE(diamond.contains({2.3F + 1.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(Vec3::approximately(first.getClosestPoint({5.0F, 0.5F, -7.0F}), {1.0F, 0.5F, -1.0F}));
    EXPECT_TRUE(Vec3::approximately(diamond.getBounds().max, {2.3F + std::sqrt(2.0F), 1.0F, std::sqrt(2.0F)}, 1e-5F));
}

// Two unit cubes, one turned 45 degrees about x and the other 45 degrees about z, show diamonds to the axis y that crosses their edges, x of the first and z of the second. Each reaches half the diagonal of a face, sqrt(2) / 2, along y, so with the second one `offset` above the first the gap along y is offset - sqrt(2). The faces see more of each other: along the face normal (1, 1, 0) / sqrt(2) of the second cube the first reaches (sqrt(2) + 2) / 4, about 0.854, against 0.5 of the second and a distance of offset / sqrt(2), and the same holds for the face normals (0, 1, 1) / sqrt(2) of the first cube, so no face separates them before an offset of about 1.914, while the axis y separates them past sqrt(2).
TEST_F(Geometry3DTest, SeparatesOrientedBoxesOnTheAxisAcrossTheirEdges) {
    const Obb3D rolled{{}, Quat::fromAxisAngle(Vec3::right(), Math::kPi / 4.0F), {0.5F, 0.5F, 0.5F}};
    const auto tilted = [](float offset) { return Obb3D{{0.0F, offset, 0.0F}, Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, Math::kPi / 4.0F), {0.5F, 0.5F, 0.5F}}; };

    const float touching = std::sqrt(2.0F);
    const Obb3D apart = tilted(touching + 0.08F);
    EXPECT_FALSE(Geometry3D::intersects(rolled, apart));
    EXPECT_FALSE(Geometry3D::intersects(apart, rolled));
    EXPECT_GT(separation(rolled, apart, Vec3::up()), 0.07F);
    for (const Vec3 face : {Vec3::right(), Vec3{0.0F, 0.0F, 1.0F}, rolled.getAxes().getColumn(1), rolled.getAxes().getColumn(2), apart.getAxes().getColumn(0), apart.getAxes().getColumn(1)}) {
        EXPECT_LT(separation(rolled, apart, face), 0.0F) << face.x << " " << face.y << " " << face.z;
    }

    EXPECT_TRUE(Geometry3D::intersects(rolled, tilted(touching)));
    EXPECT_TRUE(Geometry3D::intersects(rolled, tilted(touching - 0.05F)));
    EXPECT_TRUE(Geometry3D::intersects(tilted(touching - 0.05F), rolled));
    EXPECT_TRUE(Geometry3D::intersects(rolled, tilted(0.5F)));
}

// A floor triangle at the height of the box touches it and one just above it does not, a small triangle inside the box touches it, and a slanted triangle across the edge of the box touches it until its plane passes the edge.
TEST_F(Geometry3DTest, SeparatesTrianglesAndBoxesOnTheirAxes) {
    const Box3D box{{0.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 1.0F}};
    EXPECT_TRUE(Geometry3D::intersects(Triangle3D{{-1.0F, 0.5F, -1.0F}, {-1.0F, 0.5F, 2.0F}, {2.0F, 0.5F, -1.0F}}, box));
    EXPECT_TRUE(Geometry3D::intersects(Triangle3D{{-1.0F, 1.0F, -1.0F}, {-1.0F, 1.0F, 2.0F}, {2.0F, 1.0F, -1.0F}}, box));
    EXPECT_FALSE(Geometry3D::intersects(Triangle3D{{-1.0F, 1.1F, -1.0F}, {-1.0F, 1.1F, 2.0F}, {2.0F, 1.1F, -1.0F}}, box));
    EXPECT_TRUE(Geometry3D::intersects(Triangle3D{{0.2F, 0.2F, 0.2F}, {0.4F, 0.2F, 0.2F}, {0.2F, 0.4F, 0.2F}}, box));

    const auto slanted = [](float reach) { return Triangle3D{{reach, 0.0F, -1.0F}, {reach, 0.0F, 2.0F}, {0.0F, reach, 0.5F}}; };
    EXPECT_TRUE(Geometry3D::intersects(slanted(1.9F), box));
    EXPECT_FALSE(Geometry3D::intersects(slanted(2.1F), box));
}

TEST_F(Geometry3DTest, BoxesMergeTransformAndStayStableAtAnyScale) {
    const Box3D box = Box3D::fromCenter({1.0F, 2.0F, 3.0F}, {2.0F, 4.0F, 6.0F});
    EXPECT_EQ(box.min, Vec3(0.0F, 0.0F, 0.0F));
    EXPECT_EQ(box.max, Vec3(2.0F, 4.0F, 6.0F));
    EXPECT_TRUE(box.contains(Vec3{2.0F, 4.0F, 6.0F}));
    EXPECT_TRUE(box.intersects(Box3D{{2.0F, 0.0F, 0.0F}, {3.0F, 1.0F, 1.0F}}));
    EXPECT_FALSE(box.intersects(Box3D{{2.1F, 0.0F, 0.0F}, {3.0F, 1.0F, 1.0F}}));
    EXPECT_EQ(box.merged(Vec3{-1.0F, 5.0F, 0.0F}), Box3D({-1.0F, 0.0F, 0.0F}, {2.0F, 5.0F, 6.0F}));
    EXPECT_EQ(box.expanded(1.0F).getSize(), Vec3(4.0F, 6.0F, 8.0F));

    const Mat4 turn = Mat4::compose({10.0F, 0.0F, 0.0F}, Quat::fromAxisAngle(Vec3::up(), Math::kHalfPi), {1.0F, 1.0F, 1.0F});
    const Box3D turned = Box3D{{0.0F, 0.0F, 0.0F}, {2.0F, 1.0F, 1.0F}}.transformed(turn);
    EXPECT_TRUE(Vec3::approximately(turned.min, {10.0F, 0.0F, -2.0F}, 1e-5F));
    EXPECT_TRUE(Vec3::approximately(turned.max, {11.0F, 1.0F, 0.0F}, 1e-5F));
    EXPECT_THROW(static_cast<void>(box.transformed(Mat4::perspective({}))), std::invalid_argument);

    const std::vector<Vec3> huge{{1e30F, -1e30F, 3e29F}, {-2e30F, 5e29F, -1e30F}};
    const Box3D hugeBounds = Box3D::bounds(huge);
    EXPECT_EQ(hugeBounds.min, Vec3(-2e30F, -1e30F, -1e30F));
    EXPECT_EQ(hugeBounds.max, Vec3(1e30F, 5e29F, 3e29F));
    EXPECT_TRUE(hugeBounds.getCenter().isFinite());
    const std::vector<Vec3> tiny{{1e-30F, 0.0F, -1e-30F}, {-1e-30F, 2e-30F, 1e-30F}};
    EXPECT_TRUE(Box3D::bounds(tiny).contains(Vec3{0.0F, 1e-30F, 0.0F}));
    EXPECT_THROW(static_cast<void>(Box3D::bounds({})), std::invalid_argument);
}

TEST_F(Geometry3DTest, CullsNothingThatTheViewSees) {
    const Mat4 projection = Mat4::perspective({.fieldOfView = Math::radians(60.0F), .aspect = 1.5F, .nearPlane = 0.5F, .farPlane = 100.0F});
    const Mat4 view = Mat4::lookAt({0.0F, 2.0F, 10.0F}, {0.0F, 2.0F, 0.0F});
    const Mat4 viewProjection = projection * view;
    const Mat4 back = viewProjection.getInverse();
    const Frustum3D frustum = Frustum3D::fromMatrix(viewProjection, Mat4::DepthRange::ZeroToOne);
    ASSERT_EQ(frustum.getPlanes().size(), 6U);

    Random random(11);
    for (int index = 0; index < 1000; ++index) {
        const Vec3 ndc{random.range(-1.0F, 1.0F), random.range(-1.0F, 1.0F), random.range(0.0F, 1.0F)};
        const Vec3 inside = back.apply(ndc);
        EXPECT_TRUE(frustum.contains(inside)) << index;
        EXPECT_NE(frustum.classify(Sphere3D{inside, 0.01F}), Frustum3D::Containment::Outside) << index;
        EXPECT_NE(frustum.classify(Box3D::fromCenter(inside, {0.02F, 0.02F, 0.02F})), Frustum3D::Containment::Outside) << index;

        // A point on a face of the frustum, which rounding may put a hair outside, still counts as inside.
        Vec3 onFace = ndc;
        const int face = index % 6;
        (face < 2 ? onFace.x : (face < 4 ? onFace.y : onFace.z)) = face % 2 == 0 ? (face < 4 ? -1.0F : 0.0F) : 1.0F;
        EXPECT_TRUE(frustum.contains(back.apply(onFace))) << index;
    }

    EXPECT_EQ(frustum.classify(Sphere3D{{0.0F, 2.0F, 0.0F}, 1.0F}), Frustum3D::Containment::Inside);
    EXPECT_EQ(frustum.classify(Sphere3D{{0.0F, 2.0F, 20.0F}, 1.0F}), Frustum3D::Containment::Outside);
    EXPECT_EQ(frustum.classify(Sphere3D{{0.0F, 2.0F, 9.5F}, 1.0F}), Frustum3D::Containment::Intersecting);
    EXPECT_EQ(frustum.classify(Box3D::fromCenter({0.0F, 2.0F, -200.0F}, {1.0F, 1.0F, 1.0F})), Frustum3D::Containment::Outside);
    EXPECT_FALSE(frustum.contains({50.0F, 2.0F, 0.0F}));

    const Frustum3D endless = Frustum3D::fromMatrix(Mat4::perspective({.nearPlane = 0.5F}) * view, Mat4::DepthRange::ZeroToOne);
    EXPECT_EQ(endless.getPlanes().size(), 5U);
    EXPECT_TRUE(endless.contains({0.0F, 2.0F, -1e6F}));

    const Mat4 openGl = Mat4::perspective({.nearPlane = 0.5F, .farPlane = 100.0F, .depthRange = Mat4::DepthRange::NegativeOneToOne, .reversedDepth = false}) * view;
    const Frustum3D openGlFrustum = Frustum3D::fromMatrix(openGl, Mat4::DepthRange::NegativeOneToOne);
    EXPECT_TRUE(openGlFrustum.contains({0.0F, 2.0F, 9.0F}));
    EXPECT_FALSE(openGlFrustum.contains({0.0F, 2.0F, 9.9F}));
    EXPECT_EQ(core::EnumNames<Frustum3D::Containment>::fromName("intersecting"), Frustum3D::Containment::Intersecting);
}

TEST_F(Geometry3DTest, SeesThroughEveryPointOfTheViewInEveryRangeOfDepth) {
    const Vec3 eye{800.0F, 30.0F, -1500.0F};
    const Vec3 target{810.0F, 25.0F, -1520.0F};
    const Vec3 forward = (target - eye).getNormalized();
    const Mat4 view = Mat4::lookAt(eye, target);
    constexpr float kNear = 0.25F;

    for (const Mat4::DepthRange depthRange : {Mat4::DepthRange::ZeroToOne, Mat4::DepthRange::NegativeOneToOne}) {
        for (const bool reversedDepth : {true, false}) {
            for (const float farPlane : {100.0F, std::numeric_limits<float>::infinity()}) {
                const Mat4 viewProjection = Mat4::perspective({.fieldOfView = Math::radians(70.0F), .aspect = 1.5F, .nearPlane = kNear, .farPlane = farPlane, .depthRange = depthRange, .reversedDepth = reversedDepth}) * view;
                Random random(5);
                for (int index = 0; index < 200; ++index) {
                    const float distance = random.range(0.5F, 90.0F);
                    const Vec3 point = eye + forward * distance + Vec3{random.range(-0.4F, 0.4F), random.range(-0.3F, 0.3F), random.range(-0.4F, 0.4F)} * distance;
                    const Vec3 onScreen = viewProjection.apply(point);
                    const Ray3D ray = Ray3D::fromView(viewProjection, {onScreen.x, onScreen.y}, depthRange, reversedDepth);

                    const Vec3 toPoint = point - ray.origin;
                    EXPECT_GT(Vec3::dot(toPoint, ray.direction), 0.0F) << index;
                    EXPECT_LT(Vec3::cross(toPoint, ray.direction).getLength(), 2e-3F * distance) << index;
                    EXPECT_NEAR(Vec3::dot(ray.origin - eye, forward), kNear, 1e-3F) << index;
                    EXPECT_TRUE(std::isinf(ray.length)) << index;
                }
            }
        }
    }

    const Mat4 box = Mat4::orthographic({.left = -8.0F, .right = 8.0F, .bottom = -4.5F, .top = 4.5F, .nearPlane = 1.0F, .farPlane = 50.0F}) * view;
    const Ray3D corner = Ray3D::fromView(box, {1.0F, -1.0F}, Mat4::DepthRange::ZeroToOne, true);
    EXPECT_TRUE(Vec3::approximately(corner.direction, forward, 1e-4F));
    EXPECT_NEAR(Vec3::dot(corner.origin - eye, forward), 1.0F, 1e-3F);
    EXPECT_TRUE(Vec3::approximately(box.apply(corner.origin), {1.0F, -1.0F, 1.0F}, 1e-3F));
}

TEST_F(Geometry3DTest, RefusesViewsThatNoCameraHas) {
    const Mat4 viewProjection = Mat4::perspective({}) * Mat4::lookAt({0.0F, 0.0F, 5.0F}, {});
    EXPECT_THROW(static_cast<void>(Ray3D::fromView(viewProjection, {std::nanf(""), 0.0F}, Mat4::DepthRange::ZeroToOne, true)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Ray3D::fromView(Mat4::compose({}, Quat::identity(), {1.0F, 0.0F, 1.0F}), {0.0F, 0.0F}, Mat4::DepthRange::ZeroToOne, true)), std::invalid_argument);

    // The inverse of this matrix puts every point of the left edge of the view at infinity.
    Mat4 inverse;
    inverse.values[3] = 1.0F;
    try {
        static_cast<void>(Ray3D::fromView(inverse.getInverse(), {-1.0F, 0.0F}, Mat4::DepthRange::ZeroToOne, true));
        ADD_FAILURE() << "The view ray of a point at infinity was made.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The matrix is not the projection and view of a camera, because it puts the point of the view at no place on the near plane.");
    }
}

TEST_F(Geometry3DTest, FindsTheClosestPoints) {
    const Triangle3D triangle{{0.0F, 0.0F, 0.0F}, {4.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -4.0F}};
    EXPECT_EQ(triangle.getClosestPoint({1.0F, 5.0F, -1.0F}), Vec3(1.0F, 0.0F, -1.0F));
    EXPECT_EQ(triangle.getClosestPoint({-3.0F, 1.0F, 3.0F}), Vec3(0.0F, 0.0F, 0.0F));
    EXPECT_EQ(triangle.getClosestPoint({2.0F, 0.0F, 3.0F}), Vec3(2.0F, 0.0F, 0.0F));
    EXPECT_TRUE(Vec3::approximately(triangle.getClosestPoint({4.0F, 0.0F, -4.0F}), {2.0F, 0.0F, -2.0F}));
    EXPECT_FLOAT_EQ(triangle.getArea(), 8.0F);

    const Segment3D first{{0.0F, 0.0F, 0.0F}, {10.0F, 0.0F, 0.0F}};
    const Segment3D second{{5.0F, 3.0F, -1.0F}, {5.0F, 3.0F, 1.0F}};
    const auto [onFirst, onSecond] = Geometry3D::closestPoints(first, second);
    EXPECT_TRUE(Vec3::approximately(onFirst, {5.0F, 0.0F, 0.0F}));
    EXPECT_TRUE(Vec3::approximately(onSecond, {5.0F, 3.0F, 0.0F}));
    EXPECT_EQ(first.getClosestPoint({-4.0F, 1.0F, 0.0F}), Vec3(0.0F, 0.0F, 0.0F));
    const auto [parallelFirst, parallelSecond] = Geometry3D::closestPoints(first, Segment3D{{12.0F, 1.0F, 0.0F}, {20.0F, 1.0F, 0.0F}});
    EXPECT_TRUE(Vec3::approximately(parallelFirst, {10.0F, 0.0F, 0.0F}));
    EXPECT_TRUE(Vec3::approximately(parallelSecond, {12.0F, 1.0F, 0.0F}));

    EXPECT_TRUE(Sphere3D({}, 1.0F).intersects(Box3D{{0.5F, 0.5F, 0.5F}, {2.0F, 2.0F, 2.0F}}));
    EXPECT_FALSE(Sphere3D({}, 1.0F).intersects(Box3D{{0.7F, 0.7F, 0.7F}, {2.0F, 2.0F, 2.0F}}));
    EXPECT_TRUE(Capsule3D({}, {0.0F, 2.0F, 0.0F}, 0.5F).contains({0.4F, 1.0F, 0.0F}));
    const Obb3D placed = Obb3D::fromTransform(Box3D{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}, Transform3D{{5.0F, 0.0F, 0.0F}, Quat::identity(), {-2.0F, 1.0F, 1.0F}});
    EXPECT_EQ(placed.halfExtents, Vec3(2.0F, 1.0F, 1.0F));
    EXPECT_EQ(placed.center, Vec3(5.0F, 0.0F, 0.0F));
}

} // namespace haylen::math
