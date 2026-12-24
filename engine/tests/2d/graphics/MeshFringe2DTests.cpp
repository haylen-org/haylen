#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "2d/graphics/GpuVertex2D.hpp"
#include "2d/graphics/MeshFringe2D.hpp"

namespace haylen::graphics2d {

// Builds the fringes of meshes one pixel to the unit.
class MeshFringe2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static GpuVertex2D vertex(float x, float y) {
        return {{x, y}, {0.0F, 0.0F}, 0xFFFFFFFFU};
    }

    MeshFringe2D fringe;
};

// The outline of a mesh moves half a pixel in and a fringe fades from it to nothing half a pixel out, while an edge that two triangles share, even through vertices of their own at the same place, keeps no fringe.
TEST_F(MeshFringe2DTest, FadesTheOutlineOverOnePixel) {
    const std::array<GpuVertex2D, 4> square{vertex(0.0F, 0.0F), vertex(10.0F, 0.0F), vertex(10.0F, 10.0F), vertex(0.0F, 10.0F)};
    const std::array<std::uint32_t, 6> triangles{0, 1, 2, 0, 2, 3};
    fringe.build(square, triangles, 1.0F, {});
    ASSERT_EQ(fringe.getVertices().size(), 4U + 4U * 2U);
    EXPECT_EQ(fringe.getIndices().size(), 6U + 4U * 6U);
    EXPECT_FLOAT_EQ(fringe.getVertices()[0].position[0], 0.5F);
    EXPECT_FLOAT_EQ(fringe.getVertices()[2].position[1], 9.5F);

    for (std::size_t index = 4; index < fringe.getVertices().size(); ++index) {
        const GpuVertex2D& outer = fringe.getVertices()[index];
        EXPECT_EQ(outer.color >> 24U, 0U);
        EXPECT_TRUE(outer.position[0] == -0.5F || outer.position[0] == 10.5F) << index;
        EXPECT_TRUE(outer.position[1] == -0.5F || outer.position[1] == 10.5F) << index;
    }

    const std::array<GpuVertex2D, 6> apart{vertex(0.0F, 0.0F), vertex(10.0F, 0.0F), vertex(10.0F, 10.0F), vertex(0.0F, 0.0F), vertex(10.0F, 10.0F), vertex(0.0F, 10.0F)};
    const std::array<std::uint32_t, 6> separate{0, 1, 2, 3, 4, 5};
    fringe.build(apart, separate, 1.0F, {});
    EXPECT_EQ(fringe.getVertices().size(), 6U + 4U * 2U);
}

// Two triangles that meet tip to tip, a bowtie, meet at a corner where the normals of their four edges cancel, so the corner has no way out and its fringe stays on it.
TEST_F(MeshFringe2DTest, KeepsTheFringeOnACornerWhoseNormalsCancel) {
    const std::vector<GpuVertex2D> vertices{
        {{0.0F, 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{-10.0F, -5.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{-10.0F, 5.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{0.0F, 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{10.0F, 5.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU}, {{10.0F, -5.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
    };
    const std::vector<std::uint32_t> indices{0, 1, 2, 3, 4, 5};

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
TEST_F(MeshFringe2DTest, SkipsATriangleWithAVertexThatIsNoNumber) {
    const std::vector<GpuVertex2D> vertices{
        {{0.0F, 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
        {{10.0F, 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
        {{0.0F, 10.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
        {{std::nanf(""), 0.0F}, {0.0F, 0.0F}, 0xFFFFFFFFU},
    };

    fringe.build(vertices, std::vector<std::uint32_t>{0, 1, 2, 0, 1, 3}, 1.0F, {});
    EXPECT_EQ(fringe.getIndices().size(), 6U + 3U * 6U);
}

} // namespace haylen::graphics2d
