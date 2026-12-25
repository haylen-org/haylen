#include "3d/graphics/TexturePatches3D.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/TexturePatch3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// A ground of 100 by 100 cells of a meter whose texture repeats every 10 meters, in two material slots that take turns row by row.
class TexturePatches3DTest : public ::testing::Test {
  protected:
    static constexpr int kCells = 100;

    void SetUp() override {
        for (int row = 0; row <= kCells; ++row) {
            for (int column = 0; column <= kCells; ++column) {
                ground.positions.push_back({static_cast<float>(column), 0.0F, static_cast<float>(row)});
                ground.uv0.push_back({static_cast<float>(column) / 10.0F, static_cast<float>(row) / 10.0F});
            }
        }

        for (int row = 0; row < kCells; ++row) {
            const auto first = static_cast<std::uint32_t>(ground.indices.size());
            for (int column = 0; column < kCells; ++column) {
                const auto corner = static_cast<std::uint32_t>(row * (kCells + 1) + column);
                const std::uint32_t below = corner + kCells + 1;
                ground.indices.insert(ground.indices.end(), {corner, below, corner + 1, corner + 1, below, below + 1});
            }

            ground.submeshes.push_back({.firstIndex = first, .indexCount = kCells * 6, .material = static_cast<std::uint32_t>(row % 2)});
        }
    }

    [[nodiscard]] static bool holds(const math::Rect2D& part, const math::Vec2& place) {
        return place.x >= part.x && place.x <= part.x + part.width && place.y >= part.y && place.y <= part.y + part.height;
    }

    MeshData3D ground;
};

// Every triangle lies whole in a patch of its slot, in the space of the mesh and in the texture alike, so a view that asks by the patches in sight misses no part that it shows, and each patch covers a small part of the ground.
TEST_F(TexturePatches3DTest, CoversEveryTriangleOfASlotWithAPatch) {
    const TexturePatches3D patches(ground);
    for (const MeshData3D::Submesh& submesh : ground.submeshes) {
        const std::span<const TexturePatch3D> found = patches.find(submesh.material);
        for (std::size_t corner = submesh.firstIndex; corner < std::size_t{submesh.firstIndex} + submesh.indexCount; corner += 3) {
            // clang-format off
            EXPECT_TRUE(std::ranges::any_of(found, [&](const TexturePatch3D& patch) {
                return std::ranges::all_of(std::array{corner, corner + 1, corner + 2}, [&](std::size_t place) {
                    const std::uint32_t vertex = ground.indices[place];
                    return math::Vec3::distance(patch.sphere.center, ground.positions[vertex]) <= patch.sphere.radius + 0.001F && holds(patch.coordinates[0], ground.uv0[vertex]);
                });
            }));
            // clang-format on
        }

        for (const TexturePatch3D& patch : found) {
            EXPECT_LT(patch.sphere.radius, 40.0F);
        }
    }

    EXPECT_TRUE(patches.find(2).empty());
}

} // namespace haylen::graphics3d
