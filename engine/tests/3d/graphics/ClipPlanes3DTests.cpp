#include <gtest/gtest.h>

#include <array>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Tells what the clip planes of several owners do to the sphere of an instance.
class ClipPlanes3DTest : public ::testing::Test {
  protected:
    using Mode = ClipPlanes3D::Mode;
    using Side = ClipPlanes3D::Side;

    [[nodiscard]] static ClipPlanes3D make(Mode mode) {
        ClipPlanes3D clip;
        clip.add(kCorner, mode);
        return clip;
    }

    // Two planes that keep what lies right of the origin and above it.
    static constexpr std::array<math::Plane3D, 2> kCorner{{{.normal = {1.0F, 0.0F, 0.0F}}, {.normal = {0.0F, 1.0F, 0.0F}}}};
};

// A union cuts what lies behind any of its planes, and an intersection only what lies behind all of them, so a sphere that one plane alone keeps whole needs no cut.
TEST_F(ClipPlanes3DTest, TellsWhatEachModeDoesToASphere) {
    struct Case {
        math::Vec3 center;
        Side joined;
        Side common;
    };

    constexpr std::array<Case, 6> kCases{{
        {{2.0F, 2.0F, 0.0F}, Side::Kept, Side::Kept},
        {{2.0F, -2.0F, 0.0F}, Side::Cut, Side::Kept},
        {{-2.0F, -2.0F, 0.0F}, Side::Cut, Side::Cut},
        {{2.0F, 0.0F, 0.0F}, Side::Crossed, Side::Kept},
        {{-2.0F, 0.0F, 0.0F}, Side::Cut, Side::Crossed},
        {{0.0F, 0.0F, 0.0F}, Side::Crossed, Side::Crossed},
    }};
    for (const Case& sphere : kCases) {
        EXPECT_EQ(make(Mode::Union).classify({.center = sphere.center, .radius = 1.0F}), sphere.joined) << sphere.center.x << ", " << sphere.center.y;
        EXPECT_EQ(make(Mode::Intersection).classify({.center = sphere.center, .radius = 1.0F}), sphere.common) << sphere.center.x << ", " << sphere.center.y;
    }
}

// Each owner cuts by its own mode, so what a camera cuts stays cut whatever the intersection of a material keeps.
TEST_F(ClipPlanes3DTest, KeepsOnlyWhatEveryOwnerKeeps) {
    ClipPlanes3D clip = make(Mode::Intersection);
    clip.add(std::array{math::Plane3D{.normal = {0.0F, 0.0F, 1.0F}}}, Mode::Union);

    EXPECT_EQ(clip.classify({.center = {2.0F, -2.0F, 2.0F}, .radius = 1.0F}), Side::Kept);
    EXPECT_EQ(clip.classify({.center = {2.0F, -2.0F, -2.0F}, .radius = 1.0F}), Side::Cut);
    EXPECT_EQ(clip.classify({.center = {-2.0F, -2.0F, 2.0F}, .radius = 1.0F}), Side::Cut);
    EXPECT_EQ(clip.classify({.center = {2.0F, -2.0F, 0.0F}, .radius = 1.0F}), Side::Crossed);
}

// A ray goes on from the first place that every owner keeps, which is where it stands when the planes keep it there.
TEST_F(ClipPlanes3DTest, FindsWhereARayComesBackIntoWhatStays) {
    constexpr float kNever = std::numeric_limits<float>::infinity();
    struct Case {
        math::Ray3D ray;
        float from;
        float joined;
        float common;
    };

    const std::array<Case, 5> cases{{
        {{{-2.0F, 1.0F, 0.0F}, {1.0F, 0.0F, 0.0F}}, 0.0F, 2.0F, 0.0F},
        {{{-2.0F, -1.0F, 0.0F}, {1.0F, 0.0F, 0.0F}}, 0.0F, kNever, 2.0F},
        {{{2.0F, 1.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}}, 1.0F, 1.0F, 1.0F},
        {{{2.0F, 1.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}}, 3.0F, kNever, 3.0F},
        {{{2.0F, -1.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}}, 3.0F, kNever, kNever},
    }};
    for (const Case& cast : cases) {
        EXPECT_FLOAT_EQ(make(Mode::Union).findKept(cast.ray, cast.from), cast.joined) << cast.ray.origin.x << ", " << cast.ray.origin.y << " from " << cast.from;
        EXPECT_FLOAT_EQ(make(Mode::Intersection).findKept(cast.ray, cast.from), cast.common) << cast.ray.origin.x << ", " << cast.ray.origin.y << " from " << cast.from;
    }
}

// The cap of a plane shows in a union where the other planes keep it, and in an intersection where they cut too, since the body goes on in front of them, while another owner always cuts it by its own mode.
TEST_F(ClipPlanes3DTest, KeepsACapWhereItClosesACut) {
    constexpr math::Plane3D kFront{.normal = {0.0F, 0.0F, 1.0F}};
    constexpr math::Vec3 kAbove{0.0F, 1.0F, 1.0F};
    constexpr math::Vec3 kBelow{0.0F, -1.0F, 1.0F};
    constexpr math::Vec3 kBehind{0.0F, 1.0F, -1.0F};
    for (const Mode mode : {Mode::Union, Mode::Intersection}) {
        ClipPlanes3D clip = make(mode);
        clip.add(std::span(&kFront, 1), Mode::Union);

        const ClipPlanes3D cap = clip.getCapPlanes(0);
        EXPECT_EQ(cap.keeps(kAbove), mode == Mode::Union);
        EXPECT_EQ(cap.keeps(kBelow), mode == Mode::Intersection);
        EXPECT_FALSE(cap.keeps(kBehind));

        const ClipPlanes3D other = clip.getCapPlanes(2);
        EXPECT_TRUE(other.keeps({1.0F, 1.0F, 0.0F}));
        EXPECT_EQ(other.keeps({1.0F, -1.0F, 0.0F}), mode == Mode::Intersection);
        EXPECT_FALSE(other.keeps({-1.0F, -1.0F, 0.0F}));
    }

    // Two owners that hold the same plane keep the whole cap, not none of it.
    ClipPlanes3D twice;
    twice.add(std::span(&kFront, 1), Mode::Union);
    twice.add(std::span(&kFront, 1), Mode::Union);
    EXPECT_TRUE(twice.getCapPlanes(0).empty());
    EXPECT_TRUE(twice.getCapPlanes(1).empty());
}

TEST_F(ClipPlanes3DTest, RefusesPlanesThatCannotCut) {
    EXPECT_NO_THROW(ClipPlanes3D::check(std::vector<math::Plane3D>(ClipPlanes3D::kMaxPlanes)));
    EXPECT_THROW(ClipPlanes3D::check(std::vector<math::Plane3D>(ClipPlanes3D::kMaxPlanes + 1)), std::invalid_argument);
    EXPECT_THROW(ClipPlanes3D::check(std::array{math::Plane3D{.normal = {0.0F, 2.0F, 0.0F}}}), std::invalid_argument);
    EXPECT_THROW(ClipPlanes3D::check(std::array{math::Plane3D{.distance = std::numeric_limits<float>::infinity()}}), std::invalid_argument);
}

} // namespace haylen::graphics3d
