#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include "3d/terrain/TerrainMorph3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"

namespace haylen::terrain3d {

// Picks the chunks of terrains for viewers, checks that chunks that touch differ by one level at most and that their meshes meet without cracks, on one terrain and across tiles.
class TerrainLod3DTest : public ::testing::Test {
  protected:
    // The vertices of a chunk mesh on the edges of its square, in the world.
    struct Outline {
        float minX = 0.0F;
        float maxX = 0.0F;
        float minZ = 0.0F;
        float maxZ = 0.0F;
        std::vector<math::Vec3> points;
    };

    static constexpr float kEdge = 1e-3F;

    // A hilly terrain of 129 samples over 128 meters with chunks of 8 cells, placed at a tile of a grid.
    [[nodiscard]] static Terrain3D makeHills(int column, int row) {
        Terrain3D terrain({.resolution = 129, .size = 128.0F, .height = 40.0F, .position = {static_cast<float>(column) * 128.0F, 0.0F, static_cast<float>(row) * 128.0F}, .chunkCells = 8});
        std::vector<float> heights;
        for (int r = 0; r < 129; ++r) {
            for (int c = 0; c < 129; ++c) {
                const float x = static_cast<float>(column * 128 + c);
                const float z = static_cast<float>(row * 128 + r);
                heights.push_back(6.0F * std::sin(x * 0.37F) * std::cos(z * 0.23F) + 0.05F * x);
            }
        }

        terrain.setHeights(heights);
        return terrain;
    }

    [[nodiscard]] static Outline outline(std::span<const TerrainLod3D::Tile> tiles, const TerrainLod3D::Chunk& chunk) {
        const graphics3d::MeshData3D mesh = TerrainLod3D::buildMesh(tiles, chunk);
        const math::Vec3 origin = TerrainLod3D::getOrigin(*tiles[chunk.tile].terrain, chunk);
        Outline shape{.minX = chunk.bounds.min.x, .maxX = chunk.bounds.max.x, .minZ = chunk.bounds.min.z, .maxZ = chunk.bounds.max.z, .points = {}};
        for (const math::Vec3& position : mesh.positions) {
            const math::Vec3 point = origin + position;
            const bool onEdge = std::fabs(point.x - shape.minX) < kEdge || std::fabs(point.x - shape.maxX) < kEdge || std::fabs(point.z - shape.minZ) < kEdge || std::fabs(point.z - shape.maxZ) < kEdge;
            if (onEdge) {
                shape.points.push_back(point);
            }
        }

        return shape;
    }

    // The height of the edge of a chunk at a point of that edge, between the two vertices around it.
    [[nodiscard]] static std::optional<float> heightOnEdge(const Outline& shape, math::Vec3 point) {
        const bool alongZ = std::fabs(point.x - shape.minX) < kEdge || std::fabs(point.x - shape.maxX) < kEdge;
        const bool alongX = std::fabs(point.z - shape.minZ) < kEdge || std::fabs(point.z - shape.maxZ) < kEdge;
        const bool inside = point.x > shape.minX - kEdge && point.x < shape.maxX + kEdge && point.z > shape.minZ - kEdge && point.z < shape.maxZ + kEdge;
        if (!inside || (!alongZ && !alongX)) {
            return std::nullopt;
        }

        std::optional<math::Vec3> below;
        std::optional<math::Vec3> above;
        for (const math::Vec3& vertex : shape.points) {
            const bool sameLine = alongZ ? std::fabs(vertex.x - point.x) < kEdge : std::fabs(vertex.z - point.z) < kEdge;
            if (!sameLine) {
                continue;
            }

            const float place = alongZ ? vertex.z : vertex.x;
            const float target = alongZ ? point.z : point.x;
            if (place <= target + kEdge && (!below || place > (alongZ ? below->z : below->x))) {
                below = vertex;
            }
            if (place >= target - kEdge && (!above || place < (alongZ ? above->z : above->x))) {
                above = vertex;
            }
        }
        if (!below || !above) {
            return std::nullopt;
        }

        const float from = alongZ ? below->z : below->x;
        const float to = alongZ ? above->z : above->x;
        const float target = alongZ ? point.z : point.x;
        const float share = to - from < kEdge ? 0.0F : (target - from) / (to - from);
        return below->y + (above->y - below->y) * share;
    }

    // The height of the triangles of a mesh above a point, which must lie on one of them.
    [[nodiscard]] static float findHeight(const graphics3d::MeshData3D& mesh, float x, float z) {
        for (std::size_t index = 0; index + 2 < mesh.indices.size(); index += 3) {
            const math::Vec3 a = mesh.positions[mesh.indices[index]];
            const math::Vec3 b = mesh.positions[mesh.indices[index + 1]];
            const math::Vec3 c = mesh.positions[mesh.indices[index + 2]];
            const float area = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);
            const float second = ((x - a.x) * (c.z - a.z) - (c.x - a.x) * (z - a.z)) / area;
            const float third = ((b.x - a.x) * (z - a.z) - (x - a.x) * (b.z - a.z)) / area;
            if (second >= -kEdge && third >= -kEdge && second + third <= 1.0F + kEdge) {
                return a.y + (b.y - a.y) * second + (c.y - a.y) * third;
            }
        }

        ADD_FAILURE() << "No triangle lies under " << x << ", " << z << ".";
        return 0.0F;
    }

    // Checks every vertex on the edge of each chunk against the edges of the chunks that touch it, and checks that touching chunks differ by one level at most.
    static void expectNoCracks(std::span<const TerrainLod3D::Tile> tiles, std::span<const TerrainLod3D::Chunk> chunks) {
        std::vector<Outline> shapes;
        for (const TerrainLod3D::Chunk& chunk : chunks) {
            shapes.push_back(outline(tiles, chunk));
        }

        std::size_t checked = 0;
        for (std::size_t first = 0; first < shapes.size(); ++first) {
            for (std::size_t second = 0; second < shapes.size(); ++second) {
                if (first == second) {
                    continue;
                }

                std::size_t shared = 0;
                for (const math::Vec3& point : shapes[first].points) {
                    const std::optional<float> other = heightOnEdge(shapes[second], point);
                    if (other) {
                        ++shared;
                        ++checked;
                        EXPECT_NEAR(point.y, *other, 1e-3F) << "A crack between chunks " << first << " and " << second << ".";
                    }
                }
                // Chunks that share an edge share more than the one corner of chunks that touch diagonally.
                if (shared > 1) {
                    EXPECT_LE(std::abs(chunks[first].level - chunks[second].level), 1);
                }
            }
        }

        EXPECT_GT(checked, 0U);
    }
};

TEST_F(TerrainLod3DTest, PicksSmallChunksNearTheViewerAndLargeOnesFarAway) {
    const Terrain3D terrain = makeHills(0, 0);
    const TerrainLod3D::Tile tiles[] = {{.terrain = &terrain, .column = 0, .row = 0}};
    TerrainLod3D lod;
    const std::span<const TerrainLod3D::Chunk> chunks = lod.select(tiles, {2.0F, 10.0F, 2.0F}, {.lodDistance = 2.0F});
    ASSERT_FALSE(chunks.empty());

    int nearLevel = -1;
    int farLevel = -1;
    float covered = 0.0F;
    for (const TerrainLod3D::Chunk& chunk : chunks) {
        covered += (chunk.bounds.max.x - chunk.bounds.min.x) * (chunk.bounds.max.z - chunk.bounds.min.z);
        if (chunk.bounds.min.x == 0.0F && chunk.bounds.min.z == 0.0F) {
            nearLevel = chunk.level;
        }
        if (chunk.bounds.max.x == 128.0F && chunk.bounds.max.z == 128.0F) {
            farLevel = chunk.level;
        }
    }

    EXPECT_FLOAT_EQ(covered, 128.0F * 128.0F);
    EXPECT_EQ(nearLevel, 0);
    EXPECT_GT(farLevel, 1);
    expectNoCracks(tiles, chunks);
}

TEST_F(TerrainLod3DTest, StitchesTheEdgesThatMeetACoarserChunk) {
    const Terrain3D terrain = makeHills(0, 0);
    const TerrainLod3D::Tile tiles[] = {{.terrain = &terrain, .column = 0, .row = 0}};
    TerrainLod3D lod;
    const std::span<const TerrainLod3D::Chunk> chunks = lod.select(tiles, {60.0F, 5.0F, 30.0F}, {.lodDistance = 1.5F});
    const bool anyStitched = std::ranges::any_of(chunks, [](const TerrainLod3D::Chunk& chunk) { return chunk.stitches != 0; });
    EXPECT_TRUE(anyStitched);
    expectNoCracks(tiles, chunks);
}

// Two viewers with a small distance split the ground only right around them, which alone would put the smallest chunks beside chunks of 4 times their side, so the selection splits the ones around them too, and each edge tells whether the chunk past it is coarser or finer.
TEST_F(TerrainLod3DTest, KeepsChunksThatTouchWithinOneLevel) {
    struct Side {
        std::uint8_t edge = 0;
        math::Vec2 toward{};
    };

    const Terrain3D terrain = makeHills(0, 0);
    const TerrainLod3D::Tile tiles[] = {{.terrain = &terrain, .column = 0, .row = 0}};
    const std::array<math::Vec3, 2> viewers{{{60.0F, terrain.getSample(60, 60) + 0.5F, 60.0F}, {100.0F, terrain.getSample(100, 20) + 0.5F, 20.0F}}};
    TerrainLod3D lod;
    const std::span<const TerrainLod3D::Chunk> chunks = lod.select(tiles, viewers, {.lodDistance = 0.1F});
    ASSERT_TRUE(std::ranges::any_of(chunks, [](const TerrainLod3D::Chunk& chunk) { return chunk.level == 0; }));
    ASSERT_TRUE(std::ranges::any_of(chunks, [](const TerrainLod3D::Chunk& chunk) { return chunk.level >= 2; }));

    constexpr std::array<Side, 4> kSides{{{TerrainLod3D::kMinX, {-1.0F, 0.0F}}, {TerrainLod3D::kMaxX, {1.0F, 0.0F}}, {TerrainLod3D::kMinZ, {0.0F, -1.0F}}, {TerrainLod3D::kMaxZ, {0.0F, 1.0F}}}};
    for (const TerrainLod3D::Chunk& chunk : chunks) {
        const math::Vec3 middle = (chunk.bounds.min + chunk.bounds.max) * 0.5F;
        const float reach = (chunk.bounds.max.x - chunk.bounds.min.x) * 0.5F + 1.0F;
        for (const Side& side : kSides) {
            const float x = middle.x + side.toward.x * reach + side.toward.y;
            const float z = middle.z + side.toward.y * reach + side.toward.x;
            const auto beside = std::ranges::find_if(chunks, [x, z](const TerrainLod3D::Chunk& other) { return x > other.bounds.min.x && x < other.bounds.max.x && z > other.bounds.min.z && z < other.bounds.max.z; });
            const int difference = beside == chunks.end() ? 0 : beside->level - chunk.level;
            EXPECT_LE(std::abs(difference), 1);
            EXPECT_EQ((chunk.stitches & side.edge) != 0, difference > 0);
            EXPECT_EQ((chunk.finerEdges & side.edge) != 0, difference < 0);
        }
    }

    expectNoCracks(tiles, chunks);
}

// Every vertex of the four chunks of a level, raised by what it carries, lies on the triangles of the chunk of the next level that takes their place, so the change shows nowhere.
TEST_F(TerrainLod3DTest, CarriesTheSurfaceOfTheNextLevel) {
    const Terrain3D terrain = makeHills(0, 0);
    const TerrainLod3D::Tile tiles[] = {{.terrain = &terrain, .column = 0, .row = 0}};
    const graphics3d::MeshData3D coarse = TerrainLod3D::buildMesh(tiles, {.tile = 0, .level = 2, .column = 1, .row = 2});
    float travelled = 0.0F;
    for (int child = 0; child < 4; ++child) {
        const int column = child % 2;
        const int row = child / 2;
        const graphics3d::MeshData3D fine = TerrainMorph3D::buildMesh(TerrainLod3D::readSamples(tiles, {.tile = 0, .level = 1, .column = 2 + column, .row = 4 + row}));
        for (std::size_t vertex = 0; vertex < fine.positions.size(); ++vertex) {
            const float x = fine.positions[vertex].x + static_cast<float>(column) * 16.0F;
            const float z = fine.positions[vertex].z + static_cast<float>(row) * 16.0F;
            travelled = std::max(travelled, std::fabs(fine.uv1[vertex].x));
            EXPECT_NEAR(fine.positions[vertex].y + fine.uv1[vertex].x, findHeight(coarse, x, z), 1e-3F) << "The vertex at " << x << ", " << z << ".";
        }
    }

    EXPECT_GT(travelled, 1.0F);
}

TEST_F(TerrainLod3DTest, MeetsWithoutCracksAcrossTiles) {
    const Terrain3D west = makeHills(0, 0);
    const Terrain3D east = makeHills(1, 0);
    const Terrain3D north = makeHills(0, 1);
    const TerrainLod3D::Tile tiles[] = {{.terrain = &west, .column = 0, .row = 0}, {.terrain = &east, .column = 1, .row = 0}, {.terrain = &north, .column = 0, .row = 1}};
    TerrainLod3D lod;
    const std::span<const TerrainLod3D::Chunk> chunks = lod.select(tiles, {126.0F, 4.0F, 60.0F}, {.lodDistance = 2.0F});
    expectNoCracks(tiles, chunks);
}

TEST_F(TerrainLod3DTest, BuildsMeshesWithoutTheCellsOfHoles) {
    Terrain3D terrain({.resolution = 17, .size = 16.0F, .height = 10.0F, .position = {}, .chunkCells = 4});
    terrain.setHole(2, 2, true);
    const TerrainLod3D::Tile tiles[] = {{.terrain = &terrain, .column = 0, .row = 0}};
    const graphics3d::MeshData3D fine = TerrainLod3D::buildMesh(tiles, {.tile = 0, .level = 0, .column = 0, .row = 0});
    EXPECT_EQ(fine.positions.size(), 25U);
    EXPECT_EQ(fine.indices.size(), (32U - 6U) * 3U);
    const graphics3d::MeshData3D coarse = TerrainLod3D::buildMesh(tiles, {.tile = 0, .level = 1, .column = 0, .row = 0});
    EXPECT_EQ(coarse.indices.size(), (32U - 8U) * 3U);
    EXPECT_FLOAT_EQ(coarse.uv1.front().x, 0.5F / 17.0F);
}

// The normals at the edge of a chunk read the samples past it, so an edit there gives another revision to the chunk beside it, in one terrain and in the tile next to it, and to no chunk farther away.
TEST_F(TerrainLod3DTest, ChangesTheRevisionOfTheChunksWhoseEdgesReadAnEdit) {
    Terrain3D west = makeHills(0, 0);
    const Terrain3D east = makeHills(1, 0);
    const TerrainLod3D::Tile tiles[] = {{.terrain = &west, .column = 0, .row = 0}, {.terrain = &east, .column = 1, .row = 0}};
    // clang-format off
    const auto readRevisions = [&tiles] {
        TerrainLod3D lod;
        std::map<std::array<int, 3>, std::uint32_t> revisions;
        for (const TerrainLod3D::Chunk& chunk : lod.select(tiles, {128.0F, 4.0F, 4.0F}, {.lodDistance = 100.0F})) {
            revisions[{static_cast<int>(chunk.tile), chunk.column, chunk.row}] = chunk.revision;
        }

        return revisions;
    };
    // clang-format on

    // The sample lies one step inside the last chunk of the tile, next to both the tile beside it and the chunk before it.
    std::map<std::array<int, 3>, std::uint32_t> before = readRevisions();
    west.setSample(127, 4, 30.0F);
    std::map<std::array<int, 3>, std::uint32_t> after = readRevisions();
    EXPECT_NE((after[{0, 15, 0}]), (before[{0, 15, 0}]));
    EXPECT_NE((after[{1, 0, 0}]), (before[{1, 0, 0}]));
    EXPECT_EQ((after[{0, 14, 0}]), (before[{0, 14, 0}]));
    EXPECT_EQ((after[{1, 1, 0}]), (before[{1, 1, 0}]));

    before = after;
    west.setSample(121, 4, 30.0F);
    after = readRevisions();
    EXPECT_NE((after[{0, 14, 0}]), (before[{0, 14, 0}]));
    EXPECT_EQ((after[{0, 13, 0}]), (before[{0, 13, 0}]));
}

TEST_F(TerrainLod3DTest, RefusesTilesThatDoNotFit) {
    const Terrain3D terrain = makeHills(0, 0);
    const Terrain3D small({.resolution = 17, .size = 16.0F, .height = 10.0F, .position = {}, .chunkCells = 4});
    TerrainLod3D lod;
    const TerrainLod3D::Tile twice[] = {{.terrain = &terrain, .column = 0, .row = 0}, {.terrain = &terrain, .column = 0, .row = 0}};
    const TerrainLod3D::Tile mixed[] = {{.terrain = &terrain, .column = 0, .row = 0}, {.terrain = &small, .column = 1, .row = 0}};
    const TerrainLod3D::Tile missing[] = {{.terrain = nullptr, .column = 0, .row = 0}};
    EXPECT_THROW(static_cast<void>(lod.select(twice, math::Vec3{}, {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(lod.select(mixed, math::Vec3{}, {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(lod.select(missing, math::Vec3{}, {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(lod.select(std::span<const TerrainLod3D::Tile>(twice, 1), math::Vec3{}, {.lodDistance = 0.0F})), std::invalid_argument);
}

} // namespace haylen::terrain3d
