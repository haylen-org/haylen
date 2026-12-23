#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/procedural/manifold/ManifoldBoolean3D.hpp"
#include "haylen/3d/graphics/MeshBooleans3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/MeshChecks3D.hpp"

namespace haylen::graphics3d {

// Checks the solids that joining, cutting and intersecting meshes leave and how their faces look.
class MeshBooleans3DTest : public ::testing::Test {
  protected:
    using Operation = MeshBooleans3D::Operation;

    static constexpr float kNear = 1e-3F;

    [[nodiscard]] MeshData3D combine(const MeshData3D& first, const MeshData3D& second, const MeshBooleans3D::Options& options) {
        return MeshBooleans3D::combine(first, second, options, boolean.getClient());
    }

    // A box of 2 meters on every side.
    [[nodiscard]] static MeshData3D box() {
        return Primitives3D::box({.size = {2.0F, 2.0F, 2.0F}});
    }

    [[nodiscard]] static math::Mat4 moved(math::Vec3 offset) {
        return math::Mat4::compose(offset, {}, {1.0F, 1.0F, 1.0F});
    }

    // The least cosine between the normal of a corner and the side that its triangle faces, which is 1 where every flat face shades flat.
    [[nodiscard]] static float getWorstNormal(const MeshData3D& mesh) {
        float worst = 1.0F;
        for (std::size_t corner = 0; corner < mesh.getIndexCount(); corner += 3) {
            const std::array<std::uint32_t, 3> triangle{mesh.getCorner(corner), mesh.getCorner(corner + 1), mesh.getCorner(corner + 2)};
            const math::Vec3 face = math::Vec3::cross(mesh.positions[triangle[1]] - mesh.positions[triangle[0]], mesh.positions[triangle[2]] - mesh.positions[triangle[0]]).getNormalized();
            for (const std::uint32_t vertex : triangle) {
                worst = std::min(worst, math::Vec3::dot(face, mesh.normals[vertex]));
            }
        }
        return worst;
    }

    [[nodiscard]] static std::string messageOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::invalid_argument& failure) {
            return failure.what();
        }
        return {};
    }

    procedural3d::manifold::ManifoldBoolean3D boolean;
};

TEST_F(MeshBooleans3DTest, KeepsTheSpaceOfEachOperation) {
    struct Case {
        Operation operation{};
        float volume = 0.0F;
    };

    // The second box covers an eighth of the first one, or shares a whole side with it.
    for (const Case& expected : {Case{Operation::Union, 15.0F}, Case{Operation::Subtract, 7.0F}, Case{Operation::Intersect, 1.0F}}) {
        SCOPED_TRACE(static_cast<int>(expected.operation));
        const MeshData3D mesh = combine(box(), box(), {.operation = expected.operation, .transform = moved({1.0F, 1.0F, 1.0F})});
        EXPECT_NEAR(test::MeshChecks3D::getVolume(mesh), expected.volume, kNear);
        EXPECT_TRUE(test::MeshChecks3D::isClosed(mesh));
        EXPECT_GT(getWorstNormal(mesh), 0.999F);
        mesh.validate();
    }

    EXPECT_NEAR(test::MeshChecks3D::getVolume(combine(box(), box(), {.transform = moved({2.0F, 0.0F, 0.0F})})), 16.0F, kNear);
    EXPECT_TRUE(combine(box(), box(), {.operation = Operation::Subtract}).positions.empty());
    EXPECT_TRUE(combine(box(), box(), {.operation = Operation::Intersect, .transform = moved({3.0F, 0.0F, 0.0F})}).positions.empty());
}

// A tunnel through a wall keeps the picture of the wall where it was and shows a material of its own inside.
TEST_F(MeshBooleans3DTest, CutsAHoleWithAMaterialOfItsOwn) {
    const MeshData3D wall = box();
    const MeshData3D drill = Primitives3D::cylinder({.height = 3.0F});
    const MeshData3D mesh = combine(wall, drill, {.operation = Operation::Subtract});
    EXPECT_TRUE(test::MeshChecks3D::isClosed(mesh));
    ASSERT_EQ(mesh.submeshes.size(), 2U);

    std::size_t seen = 0;
    for (const MeshData3D::Submesh& submesh : mesh.submeshes) {
        for (std::uint32_t corner = submesh.firstIndex; corner < submesh.firstIndex + submesh.indexCount; ++corner) {
            const math::Vec3 position = mesh.positions[mesh.indices[corner]];
            const math::Vec3 normal = mesh.normals[mesh.indices[corner]];
            if (submesh.material == 1) {
                EXPECT_LT(normal.x * position.x + normal.z * position.z, -0.45F);
                continue;
            }

            if (normal.y > 0.5F) {
                const math::Vec2 coordinates = mesh.uv0[mesh.indices[corner]];
                EXPECT_NEAR(coordinates.x, (position.x + 1.0F) / 2.0F, kNear);
                EXPECT_NEAR(coordinates.y, (position.z + 1.0F) / 2.0F, kNear);
                ++seen;
            }
        }
    }
    EXPECT_GT(seen, 12U);
}

// A player digs the same rock again and again, which stays a solid of two materials.
TEST_F(MeshBooleans3DTest, DigsTheResultOfTheLastDig) {
    MeshData3D rock = Primitives3D::icosphere({.radius = 2.0F});
    const MeshData3D shovel = Primitives3D::sphere({.radius = 0.6F, .widthSegments = 12, .heightSegments = 8});
    float volume = test::MeshChecks3D::getVolume(rock);
    for (int dig = 0; dig < 8; ++dig) {
        const float turn = static_cast<float>(dig) * 0.35F;
        rock = combine(rock, shovel, {.operation = Operation::Subtract, .transform = moved({2.0F * std::cos(turn), 0.3F, 2.0F * std::sin(turn)}), .material = 1});
        const float left = test::MeshChecks3D::getVolume(rock);
        EXPECT_LT(left, volume);
        volume = left;
    }

    EXPECT_TRUE(test::MeshChecks3D::isClosed(rock));
    ASSERT_EQ(rock.submeshes.size(), 2U);
    EXPECT_EQ(rock.submeshes.back().material, 1U);
}

TEST_F(MeshBooleans3DTest, RefusesWhatIsNoSolid) {
    MeshData3D open = box();
    open.indices.resize(open.indices.size() - 3);
    MeshData3D inward = box();
    for (std::size_t corner = 0; corner < inward.indices.size(); corner += 3) {
        std::swap(inward.indices[corner], inward.indices[corner + 1]);
    }

    EXPECT_EQ(messageOf([&] { static_cast<void>(combine(box(), open, {})); }).find("The second mesh of a boolean must be closed, but 3 of its edges have no triangle on the other side, such as the one from ("), 0U);
    EXPECT_EQ(messageOf([&] { static_cast<void>(combine(inward, box(), {})); }), "The triangles of the first mesh of a boolean must face out of a space that they close, but they face into it. Turn them around.");
    EXPECT_NE(messageOf([&] { static_cast<void>(combine(box(), box(), {.transform = math::Mat4::compose({}, {}, {1.0F, 0.0F, 1.0F})})); }).find("flattens it"), std::string::npos);
}

} // namespace haylen::graphics3d
