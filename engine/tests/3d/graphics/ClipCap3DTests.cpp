#include <gtest/gtest.h>

#include <span>
#include <stdexcept>

#include "3d/graphics/ClipCap3D.hpp"
#include "haylen/3d/graphics/ClipGroup3D.hpp"
#include "haylen/3d/graphics/ClipGroups3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Reads the pattern of the caps of a body of one meter around a point, which a clip group cuts with one plane through that point.
class ClipCap3DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1e-3F;
    static constexpr math::Vec3 kNormal{0.0F, 0.0F, -1.0F};

    [[nodiscard]] static ClipCap3D makeCap(const math::Plane3D& plane, const ClipGroups3D::Frame& frame, math::Vec3 center) {
        ClipPlanes3D planes;
        planes.add(std::span(&plane, 1), ClipPlanes3D::Mode::Union);
        return {Material3D::create({}), planes, 0, frame, {.center = center, .radius = 1.0F}};
    }

    // The texture coordinates that the cap gives a point of its plane.
    [[nodiscard]] static math::Vec2 readPattern(const ClipCap3D& cap, math::Vec3 point) {
        const math::Vec3 place = cap.getTransform().getInverse().apply(point);
        return {cap.getQuad().middle.x + place.x, cap.getQuad().middle.y - place.y};
    }

    [[nodiscard]] static math::Mat4 move(math::Vec3 offset) {
        return math::Mat4::compose(offset, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    }

    static void expectNear(math::Vec2 first, math::Vec2 second) {
        EXPECT_NEAR(first.x, second.x, kTolerance);
        EXPECT_NEAR(first.y, second.y, kTolerance);
    }
};

// A body, its plane and the frame of its group that move and turn together keep the pattern of the cap on the body, and the matrix of the frame before lays the same pattern where the body was.
TEST_F(ClipCap3DTest, KeepsItsPatternOnABodyThatMovesWithTheFrameOfItsGroup) {
    constexpr math::Vec3 kCenter{0.3F, 0.2F, 0.0F};
    constexpr math::Vec3 kPoint{0.7F, 0.5F, 0.0F};
    const math::Mat4 placed = math::Mat4::compose({3.4F, 1.7F, -2.2F}, math::Quat::fromAxisAngle(math::Vec3{1.0F, 2.0F, 0.5F}.getNormalized(), 1.2F), {2.0F, 2.0F, 2.0F});
    const math::Mat4 rigid = math::Mat4::compose(placed.getTranslation(), placed.decompose().rotation, {1.0F, 1.0F, 1.0F});

    ClipGroups3D groups;
    ClipGroups3D::Options options{.planes = {{.normal = kNormal}}};
    const ClipGroup3D group = groups.add(options);
    const ClipCap3D rested = makeCap(options.planes.front(), *groups.findFrame(group, false, 0), kCenter);
    EXPECT_EQ(rested.getPreviousTransform(), rested.getTransform());

    options.planes = {math::Plane3D::fromPoint(rigid.applyVector(kNormal), rigid.apply({}))};
    options.frame = placed;
    groups.set(group, options);
    const ClipCap3D moved = makeCap(options.planes.front(), *groups.findFrame(group, false, 0), rigid.apply(kCenter));
    expectNear(readPattern(moved, rigid.apply(kPoint)), readPattern(rested, kPoint));

    const math::Vec3 before = moved.getPreviousTransform().apply(moved.getTransform().getInverse().apply(rigid.apply(kPoint)));
    EXPECT_LT(math::Vec3::distance(before, kPoint), kTolerance);

    groups.keepFrames();
    const ClipCap3D still = makeCap(options.planes.front(), *groups.findFrame(group, false, 0), rigid.apply(kCenter));
    EXPECT_EQ(still.getPreviousTransform(), still.getTransform());
}

// Two bodies on one plane share one pattern, also where the origin of the world moves by a part of a meter, far away.
TEST_F(ClipCap3DTest, JoinsThePatternsOfItsBodiesAsTheOriginOfTheWorldMoves) {
    constexpr math::Vec3 kPoint{0.9F, 0.4F, 0.0F};
    const math::DVec3 offset{250000.3, -0.6, 0.0};
    const math::Plane3D plane{.normal = kNormal};
    ClipGroups3D groups;
    const ClipGroup3D group = groups.add({.planes = {plane}});
    const math::Vec2 pattern = readPattern(makeCap(plane, *groups.findFrame(group, false, 0), {0.3F, 0.2F, 0.0F}), kPoint);
    expectNear(readPattern(makeCap(plane, *groups.findFrame(group, false, 0), {1.4F, 0.9F, 0.0F}), kPoint), pattern);

    // The bodies stand near the new origin, so their places in the world lie far from the old one.
    const math::Vec2 far = readPattern(makeCap(plane, {.now = {.position = -offset}, .before = {.position = -offset}}, {0.3F, 0.2F, 0.0F}), kPoint);
    expectNear(far, {pattern.x + 0.3F, pattern.y + 0.6F});
}

TEST_F(ClipCap3DTest, TakesTheFrameOfTheGroupThatHoldsThePlane) {
    ClipGroups3D groups;
    const math::Plane3D plane{.normal = kNormal};
    const ClipGroup3D outer = groups.add({.planes = {plane}, .shadows = true, .frame = move({5.0F, 0.0F, 0.0F})});
    const ClipGroup3D inner = groups.add({.planes = {plane, plane}, .frame = move({1.0F, 0.0F, 0.0F}), .parent = outer});
    EXPECT_EQ(groups.findFrame(inner, false, 1)->now.position.x, 1.0);
    EXPECT_EQ(groups.findFrame(inner, false, 2)->now.position.x, 5.0);
    EXPECT_EQ(groups.findFrame(inner, true, 0)->now.position.x, 5.0);
    EXPECT_FALSE(groups.findFrame(inner, false, 3));

    groups.shiftOrigin({0.25, 0.0, 0.0});
    EXPECT_EQ(groups.findFrame(inner, false, 0)->now.position.x, 0.75);
    EXPECT_EQ(groups.findFrame(inner, false, 0)->before.position.x, 0.75);
    EXPECT_THROW(groups.set(inner, {.frame = math::Mat4::compose({}, math::Quat::identity(), {1.0F, 0.0F, 1.0F})}), std::invalid_argument);
}

} // namespace haylen::graphics3d
