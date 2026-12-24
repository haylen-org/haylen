#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include "2d/graphics/GpuVertex2D.hpp"
#include "2d/graphics/MeshFringe2D.hpp"

namespace haylen::graphics2d {

// Two triangles that meet tip to tip, a bowtie, meet at a corner where the normals of their four edges cancel, so the corner has no way out and its fringe stays on it.
TEST(MeshFringe2DTest, KeepsTheFringeOnACornerWhoseNormalsCancel) {
    const std::vector<GpuVertex2D> vertices{
        {{0.0F, 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{-10.0F, -5.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{-10.0F, 5.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{0.0F, 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{10.0F, 5.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{10.0F, -5.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
    };
    const std::vector<std::uint32_t> indices{0, 1, 2, 3, 4, 5};

    MeshFringe2D fringe;
    fringe.build(vertices, indices, 1.0F, {});
    ASSERT_GT(fringe.getIndices().size(), indices.size());
    for (const GpuVertex2D& vertex : fringe.getVertices()) {
        EXPECT_TRUE(std::isfinite(vertex.position[0]) && std::isfinite(vertex.position[1]));
    }

    bool tipStays = false;
    for (const GpuVertex2D& vertex : fringe.getVertices()) {
        tipStays = tipStays || (vertex.position[0] == 0.0F && vertex.position[1] == 0.0F);
    }

    EXPECT_TRUE(tipStays);
}

// A vertex that is no number, such as one that the arithmetic of a script broke, takes the fringe from its own triangle and leaves the others theirs.
TEST(MeshFringe2DTest, SkipsATriangleWithAVertexThatIsNoNumber) {
    const std::vector<GpuVertex2D> vertices{
        {{0.0F, 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
        {{10.0F, 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
        {{0.0F, 10.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
        {{std::nanf(""), 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
    };

    MeshFringe2D fringe;
    fringe.build(vertices, std::vector<std::uint32_t>{0, 1, 2, 0, 1, 3}, 1.0F, {});
    EXPECT_EQ(fringe.getIndices().size(), 6U + 3U * 6U);
}

} // namespace haylen::graphics2d
