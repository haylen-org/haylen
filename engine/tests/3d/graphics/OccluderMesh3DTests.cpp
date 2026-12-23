#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/OccluderMesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Makes occluders of meshes and checks that their few triangles never reach out of the mesh they stand for.
class OccluderMesh3DTest : public ::testing::Test {};

// The occluder of a ball keeps no more triangles than it aims for, and even the middles of its triangles lie inside the ball, so it hides nothing that the ball shows.
TEST_F(OccluderMesh3DTest, KeepsTheTrianglesOfASolidInsideIt) {
    const MeshData3D ball = Primitives3D::icosphere({.radius = 2.0F, .subdivisions = 5, .tangents = false});
    const std::shared_ptr<const OccluderMesh3D> occluder = OccluderMesh3D::create(ball, {.triangles = 200, .maxError = 0.1F});

    EXPECT_TRUE(occluder->isClosed());
    EXPECT_LE(occluder->getTriangleCount(), 200U);
    float farthest = 0.0F;
    float nearest = std::numeric_limits<float>::infinity();
    for (std::size_t corner = 0; corner + 2 < occluder->getIndices().size(); corner += 3) {
        math::Vec3 middle;
        for (std::size_t place = 0; place < 3; ++place) {
            const math::Vec3 position = occluder->getPositions()[occluder->getIndices()[corner + place]];
            farthest = std::max(farthest, position.getLength());
            middle += position / 3.0F;
        }

        nearest = std::min(nearest, middle.getLength());
    }

    // The flat faces of the ball itself lie a little inside its radius, and the occluder still fills most of the ball.
    EXPECT_LT(farthest, 2.0F);
    EXPECT_GT(nearest, 1.4F);
}

// The vertices that the normals and the coordinates of a box split join again, so its occluder is closed, with the two triangles of each side.
TEST_F(OccluderMesh3DTest, JoinsTheVerticesThatAttributesSplit) {
    const std::shared_ptr<const OccluderMesh3D> occluder = OccluderMesh3D::create(Primitives3D::box({}));

    EXPECT_TRUE(occluder->isClosed());
    EXPECT_EQ(occluder->getPositions().size(), 8U);
    EXPECT_EQ(occluder->getTriangleCount(), 12U);
    EXPECT_EQ(occluder->getEdges().size(), 18U);
}

// The triangles of a flat wall join without moving its outline, and a room whose sides face into it keeps its size, since neither has an inside to move into.
TEST_F(OccluderMesh3DTest, JoinsOnlyTheFlatPartsOfAMeshWithoutAnInside) {
    const std::shared_ptr<const OccluderMesh3D> floor = OccluderMesh3D::create(Primitives3D::plane({.size = {8.0F, 6.0F}, .widthSegments = 20, .depthSegments = 20}), {.triangles = 90, .maxError = 0.2F});
    EXPECT_FALSE(floor->isClosed());
    EXPECT_LT(floor->getTriangleCount(), 800U);
    EXPECT_NEAR(floor->getBounds().radius, 5.0F, 1e-3F);

    const std::shared_ptr<const OccluderMesh3D> room = OccluderMesh3D::create(Primitives3D::box({.size = {4.0F, 4.0F, 4.0F}, .widthSegments = 8, .heightSegments = 8, .depthSegments = 8, .inward = true}), {.triangles = 12, .maxError = 0.2F});
    EXPECT_TRUE(room->isClosed());
    EXPECT_LT(room->getTriangleCount(), 768U);
    for (const math::Vec3 position : room->getPositions()) {
        EXPECT_NEAR(std::max({std::abs(position.x), std::abs(position.y), std::abs(position.z)}), 2.0F, 1e-3F);
    }
}

TEST_F(OccluderMesh3DTest, RefusesWhatHidesNothingOrIsOutOfRange) {
    const MeshData3D box = Primitives3D::box({});
    EXPECT_THROW(static_cast<void>(OccluderMesh3D::create(box, {.triangles = 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(OccluderMesh3D::create(box, {.triangles = OccluderMesh3D::kMaxTriangles + 1})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(OccluderMesh3D::create(box, {.maxError = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(OccluderMesh3D::create(box, {.maxError = std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);

    MeshData3D line;
    line.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}};
    line.indices = {0, 1, 2};
    EXPECT_THROW(static_cast<void>(OccluderMesh3D::create(line)), std::invalid_argument);
}

} // namespace haylen::graphics3d
