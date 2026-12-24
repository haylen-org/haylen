#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::terrain3d {

// Changes the files of terrains and tile maps in development while components hold copies of them.
class CopiedAsset3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] Terrain3DPlugin& plugin() {
        return app.engine().getService<Terrain3DPlugin>();
    }

    [[nodiscard]] nodes::Component addTerrain(float x) {
        return tree->add({.position = {x, 0.0F, 0.0F}}).addComponent(plugin().getTerrainType(), {{"terrain", "world/field.terrain3d"}});
    }

    [[nodiscard]] nodes::Component addMap() {
        return tree->add({}).addComponent(plugin().getTileMapType(), {{"map", "world/hall.tilemap3d"}});
    }

    // Writes a file of the content and reloads what was read from it, as the development session does.
    void save(const std::string& path, const std::string& text) {
        app.package().setFile("content/" + path, test::TestFiles::bytes(text));
        static_cast<void>(app.engine().getAssets().reload(path));
    }

    // clang-format off
    test::EngineFixture app{{
        {"content/world/field.terrain3d", R"({"resolution": 5, "size": 8, "chunkCells": 4})"},
        {"content/world/kit.tileset3d", R"({"tiles": []})"},
        {"content/world/hall.tilemap3d", R"({"tileset": "kit.tileset3d", "cellSize": [1, 1, 1]})"},
    }, nullptr, {.development = true}};
    // clang-format on
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
};

// The terrain that a script holds takes the new file at the place of its node, a clone too, while the one that the app edited keeps its edits through every later change.
TEST_F(CopiedAsset3DTest, GivesAChangedTerrainToTheComponentsThatLeftItAsItWas) {
    const nodes::Component ground = addTerrain(10.0F);
    const std::shared_ptr<Terrain3D> kept = plugin().getTerrain(ground);
    const nodes3d::Node3D twin = nodes3d::Node3D::from(ground.getNode()).clone();
    const std::shared_ptr<Terrain3D> cloned = plugin().getTerrain(twin.findComponent(plugin().getTerrainType()));
    const std::shared_ptr<Terrain3D> edited = plugin().getTerrain(addTerrain(30.0F));
    edited->setSample(2, 2, 1.0F);

    const std::uint32_t before = kept->getShapeRevision();
    save("world/field.terrain3d", R"({"resolution": 9, "size": 16, "chunkCells": 4})");
    EXPECT_EQ(plugin().getTerrain(ground), kept);
    EXPECT_EQ(kept->getOptions().resolution, 9);
    EXPECT_EQ(kept->getOptions().position.x, 10.0F);
    EXPECT_GT(kept->getShapeRevision(), before);
    EXPECT_EQ(cloned->getOptions().resolution, 9);
    EXPECT_EQ(edited->getOptions().resolution, 5);

    save("world/field.terrain3d", R"({"resolution": 17, "size": 16, "chunkCells": 4})");
    EXPECT_EQ(kept->getOptions().resolution, 17);
    EXPECT_EQ(edited->getOptions().resolution, 5);
    EXPECT_EQ(edited->getSample(2, 2), 1.0F);
}

TEST_F(CopiedAsset3DTest, GivesAChangedMapToTheComponentsThatLeftItAsItWas) {
    const std::shared_ptr<TileMap3D> kept = plugin().getTileMap(addMap());
    const std::shared_ptr<TileMap3D> edited = plugin().getTileMap(addMap());
    edited->clear();

    save("world/hall.tilemap3d", R"({"tileset": "kit.tileset3d", "cellSize": [2, 1, 1]})");
    EXPECT_EQ(kept->getCellSize().x, 2.0F);
    EXPECT_EQ(edited->getCellSize().x, 1.0F);
}

} // namespace haylen::terrain3d
