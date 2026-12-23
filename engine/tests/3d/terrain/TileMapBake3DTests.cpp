#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/TileMapBake3D.hpp"
#include "haylen/3d/terrain/TileOrientation3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::terrain3d {

// Joins maps of boxes and flat squares into meshes.
class TileMapBake3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] Tileset3D::Tile makeTile(const std::string& name, const graphics3d::MeshData3D& data, const graphics3d::Material3D& material, bool keepData = true) {
        return {.name = name, .mesh = graphics3d::Mesh3D::create(app.engine().getGraphics(), data, {.keepData = keepData}), .materials = {material}};
    }

    test::EngineFixture app;
    graphics3d::Material3D stone = graphics3d::Material3D::create();
    graphics3d::Material3D wood = graphics3d::Material3D::create();
    std::shared_ptr<Tileset3D> tileset = std::make_shared<Tileset3D>();
};

// The tiles that share a material draw as one part of the piece, whichever tile they come from, each where its cell and its orientation place it.
TEST_F(TileMapBake3DTest, JoinsTheTilesByTheirMaterials) {
    const graphics3d::MeshData3D cube = graphics3d::Primitives3D::box({});
    static_cast<void>(tileset->addTile(makeTile("wall", cube, stone)));
    static_cast<void>(tileset->addTile(makeTile("door", cube, wood)));
    static_cast<void>(tileset->addTile(makeTile("pillar", graphics3d::Primitives3D::box({.size = {0.5F, 1.0F, 0.5F}}), stone)));
    TileMap3D map(tileset);
    map.setTile({0, 0, 0}, {.tile = 0});
    map.setTile({1, 0, 0}, {.tile = 1});
    map.setTile({2, 0, 0}, {.tile = 2, .orientation = {TileOrientation3D::Direction::Right, 0}});

    const std::vector<TileMapBake3D::Piece> pieces = TileMapBake3D(map, {}).run();
    ASSERT_EQ(pieces.size(), 1U);
    EXPECT_EQ(pieces[0].materials, (std::vector<graphics3d::Material3D>{stone, wood}));
    ASSERT_EQ(pieces[0].mesh.submeshes.size(), 2U);
    EXPECT_EQ(pieces[0].mesh.submeshes[0].indexCount, 2U * 36U);
    EXPECT_EQ(pieces[0].mesh.submeshes[1].indexCount, 36U);

    // The boxes stand with their middle on the floor of their cells, and the pillar lies along `x` with its top at the center of its cell.
    const math::Box3D box = math::Box3D::bounds(pieces[0].mesh.positions);
    EXPECT_EQ(box.min, (math::Vec3{0.0F, -0.5F, 0.0F}));
    EXPECT_EQ(box.max, (math::Vec3{2.5F, 0.75F, 1.0F}));
}

// The pieces cut the cells on both sides of the first one alike, and each of them unwraps its lightmap.
TEST_F(TileMapBake3DTest, CutsAMapIntoPiecesWithLightmaps) {
    static_cast<void>(tileset->addTile(makeTile("floor", graphics3d::Primitives3D::box({}), stone)));
    TileMap3D map(tileset);
    map.fill({-4, 0, 0}, {5, 0, 0}, {.tile = 0});

    const std::vector<TileMapBake3D::Piece> pieces = TileMapBake3D(map, {.pieceCells = 4, .lightmap = graphics3d::MeshTools3D::UnwrapOptions{.resolution = 256}}).run();
    ASSERT_EQ(pieces.size(), 3U);
    EXPECT_EQ(math::Box3D::bounds(pieces[0].mesh.positions).max.x, 0.0F);
    EXPECT_EQ(math::Box3D::bounds(pieces[1].mesh.positions).max.x, 4.0F);
    EXPECT_EQ(math::Box3D::bounds(pieces[2].mesh.positions).max.x, 6.0F);
    for (const TileMapBake3D::Piece& piece : pieces) {
        EXPECT_EQ(piece.mesh.uv1.size(), piece.mesh.positions.size());
        EXPECT_EQ(piece.lightmapWidth, 256);
        EXPECT_EQ(piece.lightmapHeight, 256);
    }
}

// A tile whose mesh keeps no triangles stops the bake with its name and what to do.
TEST_F(TileMapBake3DTest, NamesATileWhoseTrianglesAreGone) {
    static_cast<void>(tileset->addTile(makeTile("floor", graphics3d::Primitives3D::box({}), stone, false)));
    TileMap3D map(tileset);
    map.setTile({0, 0, 0}, {.tile = 0});
    try {
        static_cast<void>(TileMapBake3D(map, {}));
        FAIL() << "The bake took a tile without triangles.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find("\"floor\" keeps no triangles in memory"), std::string::npos) << error.what();
    }
}

} // namespace haylen::terrain3d
