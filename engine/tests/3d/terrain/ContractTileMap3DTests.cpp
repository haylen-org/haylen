#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "DiggerPlugin.h"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/TileOrientation3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::terrain3d {

// A plugin of C mines the blocks of the tile map that a component of a node holds.
class ContractTileMap3DTest : public ::testing::Test {
  protected:
    static void keep(void* user, HaylenString message, HaylenString) {
        static_cast<ContractTileMap3DTest*>(user)->refusal.assign(message.data, message.size);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-digger", .entry = &haylen_plugin_c_digger}}}};
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    nodes3d::Node3D node = tree->add({});
    std::string refusal;
    HaylenError error{.user = this, .write = &keep};
};

TEST_F(ContractTileMap3DTest, ACubeThatAPluginMinesComesBackWithTheTilesAndHowTheyStood) {
    const HaylenObject object = app.engine().findObject(core::Names::intern(TEST_DIGGER_SERVICE));
    const auto& digger = *static_cast<const TestDiggerTable*>(object.table);
    EXPECT_NE(digger.mine(object.self, tree->getKey(), node.getKey(), 0, 0, 0, &error), HAYLEN_RESULT_OK);

    auto tileset = std::make_shared<Tileset3D>();
    static_cast<void>(tileset->addTile({.name = "stone"}));
    static_cast<void>(tileset->addTile({.name = "stairs"}));
    const auto map = std::make_shared<TileMap3D>(tileset);
    const TileMap3D::Tile stairs{.tile = 1, .orientation = {.up = TileOrientation3D::Direction::Back, .turns = 3}};
    map->fill({-2, -2, -2}, {2, 0, 2}, {.tile = 0});
    map->setTile({-1, 0, 1}, stairs);
    Terrain3DPlugin& plugin = app.engine().getService<Terrain3DPlugin>();
    plugin.setTileMap(node.addComponent(plugin.getTileMapType()), map);

    ASSERT_EQ(digger.mine(object.self, tree->getKey(), node.getKey(), 0, 0, 0, &error), HAYLEN_RESULT_OK) << refusal;
    EXPECT_EQ(map->size(), 75U - 18U);
    EXPECT_EQ(map->getTile({-1, 0, 1}), TileMap3D::Tile{});
    EXPECT_EQ(map->getTile({-2, 0, 1}).tile, 0);

    ASSERT_EQ(digger.putBack(object.self, tree->getKey(), node.getKey(), &error), HAYLEN_RESULT_OK) << refusal;
    EXPECT_EQ(map->size(), 75U);
    EXPECT_EQ(map->getTile({-1, 0, 1}), stairs);
}

} // namespace haylen::terrain3d
