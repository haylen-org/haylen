#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/OcclusionBuffer3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Geometry3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Triangle3D.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::graphics3d {

// Draws occluders into the buffer of a view and compares what it hides with the rays from the eye to the surface of each sphere.
class OcclusionBuffer3DTest : public ::testing::Test {
  protected:
    static constexpr float kAspect = 16.0F / 9.0F;

    // A range and a direction of depth, as a graphics API gives them.
    struct Depth {
        math::Mat4::DepthRange range = math::Mat4::DepthRange::ZeroToOne;
        bool reversed = true;
    };

    static constexpr std::array<Depth, 2> kDepths{{{math::Mat4::DepthRange::ZeroToOne, true}, {math::Mat4::DepthRange::NegativeOneToOne, false}}};

    [[nodiscard]] static math::Mat4 placedAt(math::Vec3 position) {
        return math::Mat4::compose(position, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    }

    [[nodiscard]] static OcclusionBuffer3D::Sight sightOf(const Camera3D& camera, const Depth& depth) {
        return {.viewMatrix = camera.getViewMatrix(), .projection = camera.getProjectionMatrix({kAspect, 1.0F}, depth.range, depth.reversed), .depthRange = depth.range, .layers = camera.layers, .aspect = kAspect};
    }

    void draw() {
        buffer.draw(sightOf(camera, kDepths.front()), world.getOccluders(), jobs);
    }

    // Adds an occluder of a mesh and keeps the triangles of the mesh itself, which the rays test.
    void addSolid(const MeshData3D& mesh, const std::shared_ptr<const OccluderMesh3D>& occluder, const math::Mat4& transform) {
        static_cast<void>(world.addOccluder({.transform = transform, .mesh = occluder}));
        for (std::size_t corner = 0; corner + 2 < mesh.indices.size(); corner += 3) {
            triangles.push_back({transform.apply(mesh.positions[mesh.indices[corner]]), transform.apply(mesh.positions[mesh.indices[corner + 1]]), transform.apply(mesh.positions[mesh.indices[corner + 2]])});
        }
    }

    // Whether a surface lies between the eye and the point.
    [[nodiscard]] bool blocks(math::Vec3 eye, math::Vec3 point) const {
        const math::Ray3D ray = math::Ray3D::between(eye, point);
        // clang-format off
        return std::ranges::any_of(triangles, [&ray](const math::Triangle3D& triangle) { return math::Geometry3D::raycast(ray, triangle).has_value(); });
        // clang-format on
    }

    // Points spread evenly over a sphere.
    [[nodiscard]] static std::vector<math::Vec3> spread(const math::Sphere3D& sphere, int count) {
        std::vector<math::Vec3> points;
        for (int index = 0; index < count; ++index) {
            const float height = 1.0F - 2.0F * (static_cast<float>(index) + 0.5F) / static_cast<float>(count);
            const float turn = static_cast<float>(index) * 2.399963F;
            const float side = std::sqrt(1.0F - height * height);
            points.push_back(sphere.center + math::Vec3{std::cos(turn) * side, height, std::sin(turn) * side} * sphere.radius);
        }

        return points;
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    RenderWorld3D world;
    Camera3D camera;
    OcclusionBuffer3D buffer;
    std::vector<math::Triangle3D> triangles;
};

// A camera that jumps between places of a town, a new one for each view, sees every part of a sphere that its own buffer does not hide, since the buffer of a view reads nothing of the view before it.
TEST_F(OcclusionBuffer3DTest, NeverHidesWhatShowsFromACameraThatJumps) {
    std::mt19937 random(11);
    std::uniform_real_distribution<float> across(-18.0F, 18.0F);
    std::uniform_real_distribution<float> turn(-math::Math::kPi, math::Math::kPi);
    std::uniform_real_distribution<float> radius(0.1F, 0.8F);
    const MeshData3D house = Primitives3D::box({.size = {4.0F, 5.0F, 3.0F}, .tangents = false});
    const MeshData3D rock = Primitives3D::icosphere({.radius = 2.5F, .subdivisions = 3, .tangents = false});
    const std::shared_ptr<const OccluderMesh3D> houseOccluder = OccluderMesh3D::create(house);
    const std::shared_ptr<const OccluderMesh3D> rockOccluder = OccluderMesh3D::create(rock, {.triangles = 100, .maxError = 0.1F});
    for (int index = 0; index < 14; ++index) {
        const bool stone = index % 3 == 0;
        const math::Quat rotation = math::Quat::fromAxisAngle(math::Vec3::up(), turn(random));
        const math::Mat4 transform = math::Mat4::compose({across(random), stone ? 0.0F : 2.5F, across(random)}, rotation, {1.0F, 1.0F, 1.0F});
        addSolid(stone ? rock : house, stone ? rockOccluder : houseOccluder, transform);
    }

    int hidden = 0;
    for (int jump = 0; jump < 48; ++jump) {
        const Depth& depth = kDepths[static_cast<std::size_t>(jump) % kDepths.size()];
        camera.position = {across(random), 1.7F, across(random)};
        camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), turn(random));
        const OcclusionBuffer3D::Sight sight = sightOf(camera, depth);
        const math::Mat4 viewProjection = sight.projection * sight.viewMatrix;
        buffer.draw(sight, world.getOccluders(), jobs);
        for (int index = 0; index < 60; ++index) {
            const math::Sphere3D sphere{{across(random), radius(random) * 2.0F, across(random)}, radius(random)};
            if (!buffer.hides(sphere)) {
                continue;
            }

            for (const math::Vec3 point : spread(sphere, 48)) {
                const math::Vec4 clip = viewProjection * math::Vec4::fromVec3(point, 1.0F);
                if (clip.w <= camera.nearPlane || std::abs(clip.x) > clip.w || std::abs(clip.y) > clip.w) {
                    continue;
                }

                ++hidden;
                ASSERT_TRUE(blocks(camera.position, point)) << "The view " << jump << " hid the sphere " << index << ", which shows.";
            }
        }
    }

    EXPECT_GT(hidden, 1000);
}

// A wall hides what lies wholly behind it, also across the seam of its triangles, and neither what lies before it nor what looks past its edge.
TEST_F(OcclusionBuffer3DTest, HidesOnlyWhatLiesWhollyBehindAWall) {
    camera.position = {0.0F, 0.0F, 10.0F};
    static_cast<void>(world.addOccluder({.transform = placedAt({0.0F, 0.0F, 5.0F}), .size = {4.0F, 4.0F}}));
    draw();

    EXPECT_EQ(buffer.getOccluderCount(), 1U);
    EXPECT_TRUE(buffer.hides({{0.0F, 0.0F, 0.0F}, 0.5F}));
    EXPECT_TRUE(buffer.hides({{1.5F, -1.5F, 0.0F}, 1.0F}));
    EXPECT_FALSE(buffer.hides({{0.0F, 0.0F, 7.0F}, 0.5F}));
    EXPECT_FALSE(buffer.hides({{0.0F, 0.0F, 5.0F}, 0.5F}));
    EXPECT_FALSE(buffer.hides({{3.9F, 0.0F, 0.0F}, 0.5F}));

    camera.position = {0.0F, 0.0F, -10.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    draw();
    EXPECT_TRUE(buffer.hides({{0.0F, 0.0F, 10.0F}, 0.5F})) << "A rectangle hides from both of its sides.";
}

// What shows through a door between two walls stays, and the walls hide the rest.
TEST_F(OcclusionBuffer3DTest, KeepsWhatShowsThroughAGap) {
    camera.position = {0.0F, 0.0F, 10.0F};
    static_cast<void>(world.addOccluder({.transform = placedAt({-2.5F, 0.0F, 5.0F}), .size = {4.0F, 4.0F}}));
    static_cast<void>(world.addOccluder({.transform = placedAt({2.5F, 0.0F, 5.0F}), .size = {4.0F, 4.0F}}));
    draw();

    EXPECT_FALSE(buffer.hides({{0.0F, 0.0F, 0.0F}, 0.3F}));
    EXPECT_FALSE(buffer.hides({{0.0F, 0.0F, 0.0F}, 2.0F}));
    EXPECT_TRUE(buffer.hides({{-4.0F, 0.0F, 0.0F}, 1.0F}));
    EXPECT_TRUE(buffer.hides({{4.0F, 0.0F, 0.0F}, 1.0F}));
}

// A solid hides through the sides that face the camera, so a camera inside it, which looks at the backs of its sides, sees everything, while one inside a room sees nothing of the outside.
TEST_F(OcclusionBuffer3DTest, HidesThroughTheSidesThatFaceTheCamera) {
    const math::Sphere3D outside{{0.0F, 0.0F, -10.0F}, 0.5F};
    const OccluderInstance3D solid = world.addOccluder({.mesh = OccluderMesh3D::create(Primitives3D::box({.size = {6.0F, 6.0F, 6.0F}}))});
    draw();
    EXPECT_FALSE(buffer.hides(outside));

    camera.position = {0.0F, 0.0F, 9.0F};
    draw();
    EXPECT_TRUE(buffer.hides(outside));
    world.setOccluder(solid, {.transform = math::Mat4::compose({}, math::Quat::identity(), {-1.0F, 1.0F, 1.0F}), .mesh = world.getOccluder(solid).mesh});
    draw();
    EXPECT_TRUE(buffer.hides(outside)) << "A mirrored solid faces out as well.";

    camera.position = {};
    world.setOccluder(solid, {.mesh = OccluderMesh3D::create(Primitives3D::box({.size = {6.0F, 6.0F, 6.0F}, .inward = true}))});
    draw();
    EXPECT_TRUE(buffer.hides(outside));
    EXPECT_FALSE(buffer.hides({{0.0F, 0.0F, -2.0F}, 0.5F}));
}

// A floor that runs under the camera and behind it hides the cellar under it, and an orthographic camera sees the same.
TEST_F(OcclusionBuffer3DTest, CutsTheOccludersThatReachBehindTheCamera) {
    static_cast<void>(world.addOccluder({.transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi * 0.5F), {1.0F, 1.0F, 1.0F}), .size = {100.0F, 100.0F}}));
    camera.position = {0.0F, 6.0F, 0.0F};
    camera.lookAt({0.0F, 0.0F, -6.0F});
    for (const Camera3D::Projection projection : {Camera3D::Projection::Perspective, Camera3D::Projection::Orthographic}) {
        camera.projection = projection;
        for (const Depth& depth : kDepths) {
            buffer.draw(sightOf(camera, depth), world.getOccluders(), jobs);
            EXPECT_TRUE(buffer.hides({{0.0F, -2.0F, -7.0F}, 1.0F}));
            EXPECT_FALSE(buffer.hides({{0.0F, 0.4F, -6.0F}, 0.5F}));
        }
    }
}

// A view draws only the occluders of the layers that its camera sees and that it holds in sight, and one without any hides nothing.
TEST_F(OcclusionBuffer3DTest, DrawsTheOccludersThatItsCameraSees) {
    camera.position = {0.0F, 0.0F, 10.0F};
    static_cast<void>(world.addOccluder({.transform = placedAt({0.0F, 0.0F, 5.0F}), .size = {4.0F, 4.0F}, .layers = 2}));
    static_cast<void>(world.addOccluder({.transform = placedAt({0.0F, 0.0F, 50.0F}), .size = {4.0F, 4.0F}}));
    camera.layers = 1;
    draw();
    EXPECT_EQ(buffer.getOccluderCount(), 0U);
    EXPECT_FALSE(buffer.hides({{0.0F, 0.0F, 0.0F}, 0.5F}));
    EXPECT_FALSE(buffer.hides({{500.0F, 0.0F, 0.0F}, 0.5F}));

    camera.layers = 3;
    draw();
    EXPECT_EQ(buffer.getOccluderCount(), 1U);
}

// A view of more occluders than it draws keeps those that cover the most of its sight, and drawing it again allocates nothing.
TEST_F(OcclusionBuffer3DTest, KeepsTheOccludersThatCoverTheMostWithoutAllocating) {
    camera.position = {0.0F, 0.0F, 10.0F};
    for (std::size_t index = 0; index < OcclusionBuffer3D::kMaxOccluders * 2; ++index) {
        static_cast<void>(world.addOccluder({.transform = placedAt({0.0F, 0.0F, -20.0F}), .size = {0.5F, 0.5F}}));
    }

    static_cast<void>(world.addOccluder({.transform = placedAt({0.0F, 0.0F, 5.0F}), .size = {4.0F, 4.0F}}));
    for (int warm = 0; warm < 4; ++warm) {
        draw();
    }

    EXPECT_EQ(buffer.getOccluderCount(), OcclusionBuffer3D::kMaxOccluders);
    EXPECT_TRUE(buffer.hides({{0.0F, 0.0F, 0.0F}, 0.5F}));

    const test::AllocationTracker tracker;
    draw();
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::graphics3d
