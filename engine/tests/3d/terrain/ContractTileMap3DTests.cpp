#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <optional>
#include <string>

#include "DiggerPlugin.h"
#include "RoomPlugin.h"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/TileOrientation3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::terrain3d {

// Plugins of C mine the blocks of the tile map that a component of a node holds and lay out a room of tiles of their own.
class ContractTileMap3DTest : public ::testing::Test {
  protected:
    static void keep(void* user, HaylenString message, HaylenString) {
        static_cast<ContractTileMap3DTest*>(user)->refusal.assign(message.data, message.size);
    }

    // Steps the physics world and plays frames until a ray that falls there meets a tile at the height.
    [[nodiscard]] bool standsAt(float x, float z, float height) {
        for (int step = 0; step < 600; ++step) {
            const std::optional<physics3d::RaycastHit3D> hit = physics->raycast(math::Ray3D{{x, 100.0F, z}, {0.0F, -1.0F, 0.0F}});
            if (hit && std::abs(hit->hit.point.y - height) < 0.01F) {
                return true;
            }

            physics->step(1.0F / 60.0F);
            app.frames(1);
        }

        return false;
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-digger", .entry = &haylen_plugin_c_digger}, {.id = "c-room", .entry = &haylen_plugin_c_room}}}};
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<physics3d::PhysicsWorld3D> physics = app.engine().getService<physics3d::Physics3DPlugin>().getWorld(*nodesWorld);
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

TEST_F(ContractTileMap3DTest, ARoomThatAPluginLaysOutOfItsOwnTilesCarriesWhatStandsOnIt) {
    const HaylenObject object = app.engine().findObject(core::Names::intern(TEST_ROOM_SERVICE));
    const auto& room = *static_cast<const TestRoomTable*>(object.table);
    const Terrain3DPlugin& plugin = app.engine().getService<Terrain3DPlugin>();
    const nodes::Component component = node.addComponent(plugin.getTileMapType());
    ASSERT_EQ(room.build(object.self, tree->getKey(), node.getKey(), &error), HAYLEN_RESULT_OK) << refusal;
    const std::shared_ptr<TileMap3D> map = plugin.getTileMap(component);
    ASSERT_NE(map, nullptr);
    EXPECT_EQ(map->size(), 9U);
    EXPECT_TRUE(map->getTileset()->getTile(1).mesh.isValid());
    EXPECT_TRUE(standsAt(2.5F, 2.5F, 0.25F));

    ASSERT_EQ(room.stack(object.self, 1.5F, 0.5F, &error), HAYLEN_RESULT_OK) << refusal;
    EXPECT_EQ(map->getTile({1, 1, 0}).tile, 1);
    EXPECT_TRUE(standsAt(1.5F, 0.5F, 1.25F));
}

} // namespace haylen::terrain3d
