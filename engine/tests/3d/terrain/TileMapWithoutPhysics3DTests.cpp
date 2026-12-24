#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::terrain3d {

// An app that leaves out 3D physics still draws its maps, whose tiles then collide with nothing.
TEST(TileMapWithoutPhysics3DTest, DrawsTheTilesWithoutBodies) {
    const std::map<std::string, std::string> files{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.particles3d", "haylen.physics3d.jolt", "haylen.physics3d"]}})"}};
    test::EngineFixture app(files);
    ASSERT_EQ(app.engine().findService<physics3d::Physics3DPlugin>(), nullptr);

    const std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<graphics3d::RenderWorld3D> drawn = app.engine().getService<graphics3d::Graphics3DPlugin>().getRenderWorld(*world);
    auto& plugin = app.engine().getService<Terrain3DPlugin>();
    auto tileset = std::make_shared<Tileset3D>();
    static_cast<void>(tileset->addTile({.name = "block", .mesh = graphics3d::Mesh3D::create(app.engine().getGraphics(), graphics3d::Primitives3D::box({}), {.keepData = true}), .materials = {graphics3d::Material3D::create()}, .collider = Tileset3D::Collider::Box}));
    const auto map = std::make_shared<TileMap3D>(tileset);
    map->setTile({0, 0, 0}, {.tile = 0});
    const nodes::Component component = world->getTree<nodes3d::NodeTree3D>()->add({}).addComponent(plugin.getTileMapType());
    plugin.setTileMap(component, map);

    app.frames(1);
    drawn->prepareParts();
    EXPECT_EQ(drawn->size(), 1U);
    EXPECT_TRUE(plugin.getBodies(component).empty());
}

} // namespace haylen::terrain3d
